// Budokai 3 Access reader glue for Dragon Fury .
//
// BlindChallengerX's reader (MIT) lives in b3access/core/ unchanged, with
// b3access/platform_android.c under it. This file is the seam to Dragon
// Fury itself:
//
//  - two REX_HOOK_RAWs the reader gets to itself (sprite draw, fight
//    announcement), plus the observer the texture-bind hook in
//    campaigns.cpp calls before its own crash guard runs
//  - the poll thread (16 ms, the same cadence as the PC mod thread)
//  - JNI: Kotlin starts the reader once the game library is loaded, and
//    the speech sink calls back into Kotlin's TextToSpeech
//
// Every reader handler only reads registers and guest memory, so the glue
// builds the reader's register shim from the real SDK PPCContext fields
// (no reliance on the layout the PC mod reverse-engineered), lets the
// handler observe, and then runs the real function itself. If the reader
// isn't started, or its self check has switched it off, the observers cost
// one relaxed atomic load.

#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <fstream>
#include <map>
#include <mutex>
#include <utility>
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <cstdlib>
#include <unistd.h>

#include <rex/hook.h>
#include <rex/input/input_system.h>
#include <rex/runtime.h>
#include <functional>

#include "src/ingame/hub_panel.h"  // dbz3::hub::Snapshot and friends
#include "src/ingame/tutorial.h"   // first-visit help panels; integrate.py
                                   // adds a read-only accessibility snapshot

// Dojo rank (src/pasarela.h; declared here so the glue doesn't pull ImGui in).
namespace dbz3::pasarela {
int RangoPE();
int RangoNivel(int pe);
const char* RangoNombre(int nivel);
}
// Fighter and stage names, for Quick Battle's random pick (src/modos.h,
// src/escenarios.h; declared here for the same reason).
namespace dbz3::modos { std::string Nombre(int id); }
namespace dbz3::escenarios { std::string Nombre(int registro); }
namespace dbz3::launcher { void DeferUi(std::function<void()> fn); }
extern "C" int access_hub_read_current(void);

#define B3LOG(...) __android_log_print(ANDROID_LOG_INFO, "b3access", __VA_ARGS__)

// ---- the reader's C side (platform_android.c / core) ----
extern "C" {
// The register shim access.h defines for the C files. Spelled out here
// under a different name so this file can also see the SDK's PPCContext.
struct B3Regs {
  uint64_t r3, r0, r1, r2, r4, r5, r6, r7, r8, r9, r10, r11, r12, r13, r14, r15,
      r16, r17, r18, r19, r20, r21, r22, r23, r24, r25, r26, r27, r28, r29, r30, r31;
};
using B3Handler = void (*)(B3Regs*, uint8_t*);

extern uint8_t* g_access_guest_base;
extern volatile int g_access_disabled;
extern void (*access_speech_sink)(const char* utf8, int interrupt);
void access_set_guest_base(uint8_t* b);
void* access_detour(uint32_t guest);
void access_start_android(const char* mod_dir);
void access_poll_android(void);
void game_key(int vk, int shift, int ctrl);
void speech_stop(void);
void access_set_foreground(int fg);
void access_note_game_call(void);
void fight_reload_distance(void);
void speak_utf8(const char* text, int interrupt);
int game_has_focus(void);
extern volatile uint16_t g_pad_buttons;
}

// Dragon Fury stores the guest base every frame (android_hooks.cpp), which
// is also how the poll thread knows the game is actually up.
extern std::atomic<uint8_t*> g_dragonfury_guest_base;

namespace {

std::atomic<bool> g_started{false};
std::string g_mod_dir;  // set by PollThread before anything else runs

// The PS2 modes' picture text, as optional key/value tables beside
// the reader's own text.tsv: Infinite World's mission titles, DETAILS
// blurbs and guide lines (iw-text.tsv), and Legend of Hercule's talks,
// warnings and style prologue (hercule-text.tsv, keys starting h_).
// The tables themselves aren't part of this integration: they're OCR
// of artwork from the player's own copies, so they live with their
// build and never in a repository. Without a file every lookup in it
// is empty and the screens say what they said before it existed.
std::map<std::string, std::string> g_iw_text;
bool g_iw_text_loaded = false;
std::mutex g_iw_text_mu;
const std::string& IwText(const std::string& key) {
  static const std::string kEmpty;
  std::lock_guard<std::mutex> lk(g_iw_text_mu);
  if (!g_iw_text_loaded && !g_mod_dir.empty()) {
    g_iw_text_loaded = true;
    for (const char* name : {"iw-text.tsv", "hercule-text.tsv", "b2-text.tsv"}) {
    std::ifstream f(g_mod_dir + name);
    std::string line;
    while (std::getline(f, line)) {
      const size_t t = line.find('\t');
      if (t == std::string::npos || t == 0) continue;
      std::string v = line.substr(t + 1);
      while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
      if (!v.empty()) g_iw_text[line.substr(0, t)] = v;
    }
    }
    B3LOG("reader: PS2 mode text tables: %zu entries", g_iw_text.size());
  }
  const auto it = g_iw_text.find(key);
  return it == g_iw_text.end() ? kEmpty : it->second;
}
B3Handler g_bind_tex = nullptr;    // 0x82096FF0, all screen text
B3Handler g_draw_sprite = nullptr; // 0x820959B0, skill-list icons
B3Handler g_fight_msg = nullptr;   // 0x820DEAC8, fight announcements (log)

B3Regs Shim(const PPCContext& c) {
  return {c.r3.u64,  c.r0.u64,  c.r1.u64,  c.r2.u64,  c.r4.u64,  c.r5.u64,
          c.r6.u64,  c.r7.u64,  c.r8.u64,  c.r9.u64,  c.r10.u64, c.r11.u64,
          c.r12.u64, c.r13.u64, c.r14.u64, c.r15.u64, c.r16.u64, c.r17.u64,
          c.r18.u64, c.r19.u64, c.r20.u64, c.r21.u64, c.r22.u64, c.r23.u64,
          c.r24.u64, c.r25.u64, c.r26.u64, c.r27.u64, c.r28.u64, c.r29.u64,
          c.r30.u64, c.r31.u64};
}

inline void Observe(B3Handler h, PPCContext& ctx, uint8_t* base) {
  if (!g_started.load(std::memory_order_relaxed) || g_access_disabled || !h) return;
  access_note_game_call();  // only game threads call this: the watchdog's heartbeat
  access_set_guest_base(base);
  B3Regs regs = Shim(ctx);
  h(&regs, base);
}

// ---- speech back into Kotlin ----
JavaVM* g_vm = nullptr;
jclass g_speech_class = nullptr;   // global ref
jmethodID g_on_speak = nullptr;    // static void onSpeak(String, boolean)

void SpeechSink(const char* utf8, int interrupt) {
  if (!g_vm || !g_speech_class || !g_on_speak) return;
  JNIEnv* env = nullptr;
  bool attached = false;
  if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
    if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
    attached = true;
  }
  // The reader's text is UTF-8 from the OCR table and its own messages.
  // NewStringUTF wants modified UTF-8; the table is plain English plus a
  // few accents, all of which agree between the two encodings below the
  // supplementary planes, so this is safe for what the reader says.
  jstring text = env->NewStringUTF(utf8);
  if (text) {
    env->CallStaticVoidMethod(g_speech_class, g_on_speak, text,
                              interrupt ? JNI_TRUE : JNI_FALSE);
    env->DeleteLocalRef(text);
  }
  if (env->ExceptionCheck()) env->ExceptionClear();
  if (attached) g_vm->DetachCurrentThread();
}


// ---- HUB reader (port 1.5.5.5; the original reader predates it) ----
//
// The HUB is not game text and it isn't in guest memory. hub_menu.cpp keeps
// a virtual row and cursor in host state, parks the game's own main-menu
// cursor at row 0 while it owns the screen, and hub_panel.cpp draws custom
// ImGui labels. That is why neither the #AZT text hook nor menus.c could
// see it -- menus.c would even have called the parked cursor Dragon
// Universe. Fortunately the port already publishes exactly what its panel
// draws: dbz3::hub::Snapshot() plus EntryName/EntryHelp/EntryReady/
// EntryWhy/VisibleEntries, so this polls the real state instead of guessing
// from pixels. The screens behind the entries keep private cursors with
// no such snapshot, so they get their own poll below, fed by reporters
// in the shared drawing layer they all use.
enum HubState { kHubNone, kHubRow, kHubOpen, kHubMode };
HubState g_hub_state = kHubNone;
int g_hub_cursor = -1;
int g_hub_rows = 6;
bool g_hub_owns = false;
int64_t g_hub_missing_since = 0;
uint16_t g_hub_prev_pad = 0;
int64_t g_hub_open_since = 0;  // when the open HUB first looked settled

// The first visit to the HUB (and to several modes behind it) opens the
// port's own step-by-step help panel over the screen, and that panel takes
// the controller while it's up. The emulator run on 2026-12-19 showed what
// happens if the reader doesn't know about it: the reader cheerfully
// announced the HUB menu underneath, so a blind player would press A for
// Tag Team and silently turn a help page instead. Upstream kept the
// panel's state private, so integrate.py adds a small read-only snapshot
// to tutorial.cpp -- the same localized title and page text the panel
// draws, taken under its own mutex -- and this poll lets an open panel own
// speech completely until it closes.
bool g_tutorial_open = false;
std::string g_tutorial_id;
int g_tutorial_step = 0;
// Set the poll a panel closes. Speech here interrupts, so saying "Help
// closed." on its own and then announcing the screen underneath would cut
// the first line off. Instead the next underlying announcement carries it
// as a prefix in the same utterance; only if nothing underneath announces
// within a couple of seconds (a minigame panel closing into a battle, say)
// does it go out alone.
bool g_help_closed_pending = false;
int64_t g_help_closed_since = 0;

void SpeakHub(const std::string& s) {
  if (g_help_closed_pending) {
    g_help_closed_pending = false;
    speak_utf8(("Help closed. " + s).c_str(), 1);
  } else {
    speak_utf8(s.c_str(), 1);
  }
}

void MaybeSpeakHelpClosedAlone() {
  if (g_help_closed_pending && dbz3::hub::ClockMs() - g_help_closed_since > 1800) {
    g_help_closed_pending = false;
    speak_utf8("Help closed.", 1);
  }
}

// Entry help and greyed-out reasons are bubble text, not speech, and one
// bubble carries a desktop instruction that can't be true here. Pressing A
// on a greyed Legend of Hercule still launches the PC port's ISO picker
// thread, and Motivo() appends its notice on a second line: "Pick the ISO
// in the window that just opened (if you can't see it, check the
// taskbar)." On Android the reason above it already says the useful thing
// -- import your copy in Settings > Gateway -- so drop the picker line by
// its taskbar wording (the English and Spanish strings, plus the taskbar
// word in the other launcher languages), keep every other line, including
// the picker's done and error notices, and turn the remaining newlines
// into spaces. The visual bubble may still show the desktop line; this
// only fixes what the reader says, and doesn't patch upstream's drawing.
std::string CleanSpeech(const char* raw) {
  static const char* const kTaskbar[] = {"taskbar", "barra de tareas",
                                         "Taskleiste", "barre des t",
                                         "barra delle applicazioni"};
  std::string out;
  const std::string s = raw ? raw : "";
  size_t i = 0;
  while (i <= s.size()) {
    size_t j = s.find('\n', i);
    if (j == std::string::npos) j = s.size();
    std::string line = s.substr(i, j - i);
    i = j + 1;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    const size_t first = line.find_first_not_of(' ');
    if (first == std::string::npos) continue;
    line.erase(0, first);
    bool picker = false;
    for (const char* k : kTaskbar) picker = picker || line.find(k) != std::string::npos;
    if (picker) continue;
    if (!out.empty()) out += ' ';
    out += line;
    if (j == s.size()) break;
  }
  return out;
}

std::string TutorialText(const dbz3::ingame::tutorial::AccessibilitySnapshot& t) {
  // Exactly what the panel draws: its title, its "k / n" counter, the
  // page itself, and its button bar (A Next, or Finish on the last page;
  // B Close, which only closes for this session; Y Don't show again).
  std::string s = (t.title.empty() ? std::string("Help") : t.title + " help") + ", page " +
                  std::to_string(t.step) + " of " + std::to_string(t.total) + ". " +
                  CleanSpeech(t.text.c_str());
  if (s.empty() || (s.back() != '.' && s.back() != '!' && s.back() != '?')) s += '.';
  s += t.step < t.total ? " A: Next. B: Close. Y: Don't show again."
                        : " A: Finish. B: Close. Y: Don't show again.";
  return s;
}

// True while a help panel owns the screen (and therefore speech). The
// caller updates the pad history before calling this, so the A that
// finishes a panel can't leak through as a fresh press on the menu
// underneath.
bool TutorialPoll() {
  const auto t = dbz3::ingame::tutorial::SnapshotForAccessibility();
  if (t.open) {
    // A panel over the HUB or a mode means the native main menu still
    // isn't the screen the player is on, so menus.c stays suppressed.
    g_hub_owns = true;
    if (!g_tutorial_open || t.id != g_tutorial_id || t.step != g_tutorial_step) {
      g_tutorial_open = true;
      g_tutorial_id = t.id;
      g_tutorial_step = t.step;
      g_help_closed_pending = false;  // a new panel supersedes an old close
      speak_utf8(TutorialText(t).c_str(), 1);
    }
    return true;
  }
  if (g_tutorial_open) {
    g_tutorial_open = false;
    g_tutorial_id.clear();
    g_tutorial_step = 0;
    g_help_closed_pending = true;
    g_help_closed_since = dbz3::hub::ClockMs();
  }
  return false;
}

// The HUB's own bubble, reported by hub_panel.cpp's DrawHelp: the entry
// it describes, an optional title line (the challenge lists), the body,
// and the marks line -- records, wallet, campaign progress and rank,
// which EntryHelp alone never carried.
struct HubBubble {
  int entry = -999;
  std::string title, body, marks;
  int64_t ms = 0;
};
HubBubble g_hub_bubble;
std::mutex g_hub_bubble_mu;

std::string HubRank() {
  const int pe = dbz3::pasarela::RangoPE();
  return "Rank: " + std::string(dbz3::pasarela::RangoNombre(dbz3::pasarela::RangoNivel(pe))) +
         " (" + std::to_string(pe) + " PE).";
}

std::string HubRowText() {
  // The virtual HUB row sits after the last native row, so with six native
  // rows it really is 7 of 7 (Dragon Arena makes it 8 of 8).
  return "HUB, " + std::to_string(g_hub_rows + 1) + " of " + std::to_string(g_hub_rows + 1) +
         ". Tag Team, Online, quick battle, challenges and this version's new modes. " + HubRank() +
         " Press A to open.";
}

std::string HubEntryText(int e, bool with_rank) {
  using namespace dbz3::hub;
  int vis[kMaxEntries];
  const int n = VisibleEntries(vis);
  int pos = 0;
  while (pos < n && vis[pos] != e) ++pos;
  if (pos == n) pos = 0;
  std::string s = EntryName(e);
  s += ", " + std::to_string(pos + 1) + " of " + std::to_string(n);
  if (n > kPerPage)
    s += ", page " + std::to_string(pos / kPerPage + 1) + " of " +
         std::to_string((n + kPerPage - 1) / kPerPage);
  s += ". ";
  // The drawn bubble, when it's fresh and describes this entry, says
  // more than EntryHelp does: the challenge lists and the classic
  // challenge for Tower/Survival/Kumite, the last Quick Battle, and a
  // marks line with records, the wallet, Gateway campaign progress
  // and the dojo rank. Prefer it, and fall back to the entry's own
  // help and reason when the panel hasn't drawn it yet.
  HubBubble b;
  {
    std::lock_guard<std::mutex> lk(g_hub_bubble_mu);
    b = g_hub_bubble;
  }
  if (b.entry == e && !b.body.empty() && ClockMs() - b.ms < 3000) {
    if (!EntryReady(e)) s += "Unavailable. ";
    if (!b.title.empty()) s += CleanSpeech(b.title.c_str()) + ". ";
    s += CleanSpeech(b.body.c_str());
    if (!b.marks.empty()) {
      if (s.back() != '.' && s.back() != '!' && s.back() != '?') s += '.';
      s += " " + CleanSpeech(b.marks.c_str()) + ".";
    } else if (with_rank) {
      s += " " + HubRank();
    }
    return s;
  }
  if (!EntryReady(e)) {
    // Greyed out: the bubble shows the gate's own reason when there is one,
    // otherwise the help plus "Coming soon." Say what the screen says.
    if (const char* why = EntryWhy(e)) s += "Unavailable. " + CleanSpeech(why);
    else s += "Unavailable. " + CleanSpeech(EntryHelp(e)) + " Coming soon.";
  } else {
    s += CleanSpeech(EntryHelp(e));
  }
  if (with_rank) s += " " + HubRank();
  return s;
}

std::string HubModeText(int e, bool opening) {
  using namespace dbz3::hub;
  if (e == kQuick) {
    // Quick Battle has no screen of its own: hub_menu.cpp picks random
    // fighters and a stage and goes straight to the fight, and
    // LastQuick() exposes exactly that pick. Name the matchup, since
    // otherwise the first thing a blind player learns is the fight
    // itself.
    int p1 = 0, p2 = 0, stage = 0;
    if (LastQuick(&p1, &p2, &stage))
      return std::string("Quick Battle") + (opening ? " starting" : "") + ": " +
             dbz3::modos::Nombre(p1) + " versus " + dbz3::modos::Nombre(p2) + ", " +
             dbz3::escenarios::Nombre(stage) + ".";
    return opening ? "Quick Battle starting." : "Quick Battle.";
  }
  if (e == kOnline)
    return std::string("Online.") + (opening ? " Opening the Duel menu." : "");
  if (e == kSatan)
    // The legend's own screens all speak; this fallback only shows
    // when saved progress drops straight into a fight that's still
    // loading (measured: it used to claim the screen wasn't spoken).
    return std::string("Legend of Hercule") + (opening ? " opened." : ".") +
           " Its screen speaks as soon as it draws.";
  // The panel poll normally speaks the mode's own screen first, and
  // this is only the fallback for a screen that draws nothing through
  // the shared layer (the PS2-native Gateway screens, mostly). Say so
  // plainly rather than pretending.
  return std::string(EntryName(e)) + (opening ? " opened." : ".") +
         " This screen doesn't draw through the menus the reader can read, so it isn't spoken.";
}

// ---- host panels behind the HUB (and the port's other own screens) ----
//
// Nearly every screen the port draws itself goes through one shared
// layer, src/ingame/game_style.cpp: Banner carries the title, MenuText
// and MenuTextB3 carry every row with its centre, size, selected flag
// and greyed flag, Speech carries the explanatory bubble, HelpLine the
// button line, and TeamStrip the Tag Team picks on the character wheel.
// integrate.py adds one reporter call to each of those, so this poll
// reads the real state the port drew -- the same localized strings, in
// the same frame -- instead of scraping pixels or keeping a private
// cursor hook per mode. One layer covers Tag Team, Online, the
// challenge selector (Tower/Survival/Kumite), Mission 100, Hero Mode,
// Ranking, the Laboratory, the Gateway menu, costume colour, and the
// between-fight and final screens, because upstream built them all
// from the same pieces.
//
// A frame only counts as a panel when it has a title, a bubble, or a
// button line with something selected. Fight HUD text (mode rules, boss
// armour, partner cards, the online ping badge) has none of those, so
// nothing here talks over a fight, and the original reader's behaviour
// in combat doesn't change at all. Help panels still outrank this, and
// the HUB row and menu keep their dedicated logic above -- the HUB
// draws an empty bubble and no Banner, so it never looks like a panel.
//
// Speech works by diffing. A new screen announces its title, what's
// selected, the bubble and the controls. A change on the same screen
// announces only the selected items that actually changed, plus the
// bubble if it changed. That matters because these screens mark more
// than the cursor as selected: the challenge selector marks the
// fighter header too, the Laboratory marks its table headers, Hero
// Mode marks the tab and the current style. Repeating all of that on
// every press would be miserable. R3/F5 reads the whole screen, which
// is how tables (Ranking, Lab frame data) stay reachable even though
// only one row of them is ever selected.
struct PanelItem {
  std::string text;
  float x = 0, y = 0, size = 0;
  bool selected = false, disabled = false;
};
struct PanelTeam {
  bool mirror = false, active = false, done = false;
  int slots = 0;
  std::string names;  // comma-joined by the reporter
};
struct Panel {
  std::string title, bubble;
  std::vector<PanelItem> items;
  std::vector<std::pair<std::string, std::string>> help;
  std::vector<PanelTeam> teams;
  std::vector<std::array<float, 4>> rects;  // cursor highlights
  bool Empty() const {
    return title.empty() && bubble.empty() && items.empty() && help.empty() && teams.empty();
  }
  bool IsPanel() const {
    if (!title.empty() || !bubble.empty()) return true;
    if (help.empty()) return false;
    if (!teams.empty()) return true;
    for (const auto& i : items)
      if (i.selected) return true;
    return false;
  }
};
std::mutex g_panel_mu;
Panel g_panel_cur, g_panel_latest;
int g_panel_frame = -1;
int64_t g_panel_latest_ms = 0;

void PanelFrame(int frame) {  // caller holds g_panel_mu
  if (frame == g_panel_frame) return;
  if (!g_panel_cur.Empty()) {
    g_panel_latest = std::move(g_panel_cur);
    g_panel_latest_ms = dbz3::hub::ClockMs();
  }
  g_panel_cur = Panel{};
  g_panel_frame = frame;
}

// Animated trailing dots ("Waiting", "Waiting.", "Waiting..") must not
// retrigger speech three times a second, so items and bubbles lose
// their final dot run; the joiner puts sentence punctuation back.
std::string PanelClean(const char* raw) {
  std::string s = CleanSpeech(raw);
  while (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

std::string Sentence(const std::string& s) {
  if (s.empty()) return s;
  return (s.back() == '.' || s.back() == '!' || s.back() == '?') ? s : s + ".";
}

std::string HelpText(const Panel& p) {
  std::string s;
  for (const auto& [b, t] : p.help) {
    if (t.empty() && b.empty()) continue;
    if (!s.empty()) s += ". ";
    std::string button = b;
    if (button == "PAD") button = "D-pad";
    if (button.find("\xe2\x86\x90") != std::string::npos) button = "Left/right";
    s += button;
    if (!t.empty()) s += ": " + t;
  }
  return s;
}

// "2 of 5" where the layout really is a list: items sharing roughly
// the same centre x and font size, counted by distinct y. Table cells
// and headers mostly sit alone at their x, so they don't get invented
// counts, while menu rows do.
std::string PositionText(const Panel& p, const PanelItem& it) {
  // Only the cursor gets a count. Headers, table cells and page titles
  // are marked selected too, and counting their neighbours invented
  // lists that aren't there ("Startup, 1 of 7" in the Laboratory).
  // Tag Team doesn't highlight a greyed row, so a panel with no
  // highlights at all falls back to counting.
  if (!p.rects.empty()) {
    bool in = false;
    for (const auto& r : p.rects)
      in = in || (it.x >= r[0] - 4 && it.x <= r[2] + 4 && it.y >= r[1] - 4 && it.y <= r[3] + 4);
    if (!in) return {};
  }
  std::vector<float> ys;
  for (const auto& o : p.items) {
    if (std::abs(o.x - it.x) > std::max(36.0f, it.size)) continue;
    if (it.size > 0 && (o.size < it.size * 0.90f || o.size > it.size * 1.10f)) continue;
    bool seen = false;
    for (float y : ys) seen = seen || std::abs(y - o.y) < 8.0f;
    if (!seen) ys.push_back(o.y);
  }
  if (ys.size() < 2 || ys.size() > 40) return {};
  std::sort(ys.begin(), ys.end());
  int pos = 0;
  for (size_t i = 0; i < ys.size(); ++i)
    if (std::abs(ys[i] - it.y) < 8.0f) pos = int(i);
  return ", " + std::to_string(pos + 1) + " of " + std::to_string(ys.size());
}

std::vector<const PanelItem*> SelectedItems(const Panel& p) {
  std::vector<const PanelItem*> out;
  for (const auto& i : p.items)
    if (i.selected && !i.text.empty()) out.push_back(&i);
  std::sort(out.begin(), out.end(), [](const PanelItem* a, const PanelItem* b) {
    return std::abs(a->y - b->y) > 10.0f ? a->y < b->y : a->x < b->x;
  });
  return out;
}

std::string ItemText(const Panel& p, const PanelItem& it, bool position) {
  std::string s = it.text;
  if (position) s += PositionText(p, it);
  // Only a selected greyed item is called unavailable. Hero Mode dims
  // every unselected row with the same flag, so the flag alone doesn't
  // mean "you can't have this" -- the bubble says why when it does.
  if (it.selected && it.disabled) s += ". Unavailable";
  return s;
}

std::string TeamsText(const Panel& p) {
  std::string s;
  for (const auto& t : p.teams) {
    if (!s.empty()) s += ". ";
    s += t.mirror ? "Rival team" : "Your team";
    s += ": " + (t.names.empty() ? std::string("empty") : t.names);
    const int picked = t.names.empty() ? 0 : 1 + int(std::count(t.names.begin(), t.names.end(), ','));
    s += " (" + std::to_string(picked) + " of " + std::to_string(t.slots) + ")";
    if (t.done) s += ", ready";
    else if (t.active) s += ", picking now";
  }
  return s;
}

// The Laboratory changes its button line per row ("A: Practice" /
// "A: Change"), so the title alone says which screen this is; a
// changed button line gets spoken as a change, below. Titleless
// overlays (team picking on the wheel) key on their controls instead.
std::string PanelKey(const Panel& p) { return p.title.empty() ? HelpText(p) : p.title; }

std::string PanelSignature(const Panel& p) {
  std::string s = PanelKey(p) + "|" + HelpText(p) + "|" + p.bubble + "|" + TeamsText(p);
  for (const PanelItem* i : SelectedItems(p)) s += "|" + i->text + (i->disabled ? "!" : "");
  return s;
}

std::string PanelFullText(const Panel& p) {
  std::string s;
  auto add = [&](const std::string& part) {
    if (part.empty()) return;
    if (!s.empty()) s += " ";
    s += Sentence(part);
  };
  add(p.title);
  // Every drawn item, top to bottom, items on one line joined with
  // commas: that's the Ranking table and the Lab's frame data, not
  // just the row the cursor happens to sit on.
  std::vector<const PanelItem*> items;
  for (const auto& i : p.items)
    if (!i.text.empty()) items.push_back(&i);
  std::sort(items.begin(), items.end(), [](const PanelItem* a, const PanelItem* b) {
    return std::abs(a->y - b->y) > 10.0f ? a->y < b->y : a->x < b->x;
  });
  std::string line;
  float line_y = 0;
  for (const PanelItem* i : items) {
    if (!line.empty() && std::abs(i->y - line_y) > 10.0f) {
      add(line);
      line.clear();
    }
    if (line.empty()) line_y = i->y;
    else line += ", ";
    line += i->text + (i->selected ? " (selected)" : "");
  }
  add(line);
  add(TeamsText(p));
  add(p.bubble);
  const std::string h = HelpText(p);
  if (!h.empty()) add("Controls. " + h);
  return s;
}

Panel g_panel_announced;
bool g_panel_have_announced = false;
std::string g_panel_pending_sig;
int64_t g_panel_pending_since = 0;
// A mode launched from the HUB whose screen hasn't spoken yet. If no
// panel shows up (Quick Battle goes straight to a fight; Online loads
// the Duel menu first), the mode gets named anyway rather than leaving
// silence.
int g_mode_pending_entry = -1;
int64_t g_mode_pending_since = 0;

bool CurrentPanel(Panel* out) {
  std::lock_guard<std::mutex> lk(g_panel_mu);
  if (dbz3::hub::ClockMs() - g_panel_latest_ms > 700) return false;
  if (!g_panel_latest.IsPanel()) return false;
  *out = g_panel_latest;
  return true;
}

// ---- Gateway Infinite World (Dragon Mission map, card, result) ----
//
// Spike, 2026-12-19. These screens draw Infinite World's own artwork,
// so the shared panel layer above can't read them -- the map is a help
// line to it, and the card is a rival name with no cursor. Their state
// is structured, though, and integrate.py has pasarela_iw.cpp report
// it once a frame: the mission table from the player's copy (fighters,
// stage, time, condition, prize), progress and best ranks, and the
// exact reason a spot can't be played in Budokai 3. Each report
// carries what a fresh screen should say, what a change on the same
// screen should say, and the whole screen for R3/F5. This poll does
// the same settling and de-duplication as the panel poll, adds the
// controls the first time each kind of screen appears in a session,
// and keeps the panel reader quiet while one of these screens is up.
//
// Sound-first, on purpose: nothing here speaks during a story scene
// (Historia() returns before the map reports, and the original English
// voices carry those), and nothing speaks in a fight, where the
// original reader's tones and callouts already do the work. Mission
// titles, story blurbs, Bulma's guide line and minigame titles are
// pictures with stable numbers; they're named as missing on R3 rather
// than guessed at, and an offline OCR table is the full stage's job.
struct IwScreen {
  std::string kind, signature, entry, change, full;
  int64_t ms = 0;
};
std::mutex g_iw_mu;
IwScreen g_iw_latest;
IwScreen g_iw_announced;
bool g_iw_have_announced = false;
std::string g_iw_pending_sig;
int64_t g_iw_pending_since = 0;
int64_t g_iw_missing_since = 0;
std::vector<std::string> g_iw_seen_kinds;

bool CurrentIw(IwScreen* out) {
  std::lock_guard<std::mutex> lk(g_iw_mu);
  // 800 ms, not a frame or two: on the way out of brightness the
  // stale panel underneath spoke "27/128" a second time before the
  // map arrived. Screens that legitimately follow an IW screen
  // (Shenron) just settle a beat longer.
  if (g_iw_latest.kind.empty() || dbz3::hub::ClockMs() - g_iw_latest.ms > 800) return false;
  *out = g_iw_latest;
  return true;
}

std::string IwControls(const std::string& kind) {
  if (kind == "map")
    return " Controls: RT and LT step through this saga's open missions in number order, the D-pad "
           "moves between nearby spots including minigames and crystal balls, A selects, LB and RB change "
           "saga, Y opens Fighter's Road, START opens the save menu, BACK shows or hides the guide, B quits, R3 repeats this "
           "with progress.";
  if (kind == "card")
    return " Controls: up and down choose, left and right change the difficulty, A confirms, B "
           "returns to the map, R3 reads the whole card.";
  if (kind == "skill")
    return " Controls: up and down move through the capsules, LB, RB, left or right switches "
           "between all capsules and locked ones, B goes back, R3 repeats this.";
  if (kind == "save")
    return " Controls: up and down choose, A selects, START goes back to the map, Y opens "
           "brightness. Careful: B leaves for the main menu.";
  if (kind == "h_title")
    return " Controls: START or A chooses the difficulty, B quits to the HUB, R3 repeats this.";
  if (kind == "h_difficulty")
    return " Controls: up and down choose, A or START starts the legend, B quits, R3 reads the "
           "whole sign.";
  if (kind == "h_prologue")
    return " Controls: A turns the page, START skips the prologue, B quits, R3 reads the "
           "picture text on this page.";
  if (kind == "h_board")
    return " Controls: A or START starts the fight, whenever you're ready; the talk doesn't have "
           "to finish first. B quits and keeps your progress, R3 reads the talk, the warning and "
           "the fight's terms.";
  if (kind == "h_result")
    return " The tally moves on by itself; A finishes the count at once. R3 reads where the "
           "points came from.";
  if (kind == "h_defeat")
    return " Controls: A retries this challenger, B quits and keeps your progress, R3 repeats "
           "this.";
  if (kind == "h_final")
    return " Controls: START moves through the ending, R3 reads the whole screen again.";

  if (kind == "b2_board")
    return " Controls: LT and RT step the list you're in, your pieces first and then the neighbouring "
           "spaces once you've aimed with A, and the D-pad still moves by direction if you'd rather. "
           "A chooses a piece and then commits the move, B backs out of aiming or ends that piece's "
           "turn, X searches the space you're on, RB opens Edit Skills, Y or START opens the menu, "
           "and R3 reads the whole board: your pieces, every rival you can see, the Dragon Balls your "
           "radar gives you, Dende, the carpets and what's lying in the open. "
           "L3 steps through everything you can head for, nearest first, with the number of steps and "
           "the first direction; LB and L3 steps back.";
  if (kind == "b2_stage")
    return " Controls: A or START begins the stage, Y quits, R3 repeats this.";
  if (kind == "b2_ally")
    return " Controls: left and right, or LB and RB, move along the row, A marks a partner, B unmarks "
           "the one you're on, R3 reads the whole row.";
  if (kind == "b2_ally_confirm")
    return " Controls: any direction switches between the two answers, A confirms, B goes back.";
  if (kind == "b2_battle")
    return " Controls: A or START starts the fight, and there's no way to back out of a contact, "
           "R3 reads the terms and the whole board first.";
  if (kind == "b2_message" || kind == "b2_capsule")
    return " A closes it, R3 reads it with the whole board.";
  if (kind == "b2_scene")
    return " R3 says who's speaking.";
  if (kind == "b2_wish")
    return " Controls: up and down move through the wishes and the list wraps, A makes the wish, "
           "Y quits without one, R3 repeats where you are.";
  if (kind == "b2_result" || kind == "b2_menu" || kind == "b2_shenron" || kind == "b2_wait")
    return " R3 reads the whole picture.";
  if (kind == "b2_ship_mode")
    return " Controls: A continues, B quits, R3 reads the bar, the next prize and all four floors.";
  if (kind == "b2_ship_trial")
    return " Controls: up and down choose the floor, A goes to the fighters, B goes back, R3 explains "
           "this floor and the prize bar.";
  if (kind == "b2_ship_fighter" || kind == "b2_ship_rival")
    return " Controls: left and right turn the wheel, LB and RB change roster page, A confirms, "
           "B goes back, R3 repeats this with the floor's rules.";
  if (kind == "b2_ship_menu")
    return " Controls: up and down choose, A confirms, B goes back to the wheel.";
  if (kind == "b2_ship_stage")
    return " Controls: left and right choose, Y jumps to random, A starts the fight, B goes back.";
  if (kind == "b2_ship_result")
    return " A skips the counting, R3 reads the bar and the next prize.";
  if (kind == "brightness")
    return " Controls: left and right adjust, hold LB or RB with them for bigger steps, Y "
           "restores the default, A or B saves and goes back.";
  return {};
}

void IwPoll() {
  if (!game_has_focus()) return;
  IwScreen s;
  if (!CurrentIw(&s)) {
    // The map intro and saga transitions stop reporting for a moment,
    // and forgetting the screen instantly made the entry line speak
    // twice. A fight or a story scene lasts far longer than this.
    if (!g_iw_missing_since) g_iw_missing_since = dbz3::hub::ClockMs();
    if (dbz3::hub::ClockMs() - g_iw_missing_since > 5000) g_iw_have_announced = false;
    g_iw_pending_sig.clear();
    return;
  }
  g_iw_missing_since = 0;
  g_mode_pending_entry = -1;  // the mode's own screen is speaking for itself
  if (g_iw_have_announced && s.signature == g_iw_announced.signature) {
    g_iw_pending_sig.clear();
    return;
  }
  // The same settle as the panels: the condition sentence runs a frame
  // behind a cursor move, saga changes animate for a few seconds, and
  // a fast scroll should coalesce into where the player stopped.
  const int64_t now = dbz3::hub::ClockMs();
  if (s.signature != g_iw_pending_sig) {
    g_iw_pending_sig = s.signature;
    g_iw_pending_since = now;
    return;
  }
  if (now - g_iw_pending_since < 160) return;
  g_iw_pending_sig.clear();
  const bool fresh = !g_iw_have_announced || s.kind != g_iw_announced.kind;
  std::string text = fresh ? s.entry : s.change;
  // A deliberately silent screen (the board while a script drives)
  // must not swallow its controls into an empty line, or mark the
  // kind seen before it has ever said anything.
  if (fresh && !text.empty() && std::find(g_iw_seen_kinds.begin(), g_iw_seen_kinds.end(), s.kind) ==
                   g_iw_seen_kinds.end()) {
    g_iw_seen_kinds.push_back(s.kind);
    // The Hercule tally moves on about four seconds after it draws
    // (measured), so its spoken line carries no controls; R3 still
    // appends them to the breakdown.
    if (s.kind != "h_result") text += IwControls(s.kind);
  }
  g_iw_announced = s;
  g_iw_have_announced = true;
  if (!text.empty()) SpeakHub(text);
}

// ---- Infinite World condition progress, in the fight ----
//
// The port already judges every condition itself, from guest memory,
// in pasarela.cpp's VigilarCombate and the training watchers in
// pasarela_misiones.cpp: basic hits that took health without ki spent,
// an attack in an Endure mission, guards/dodges/teleports by action
// code, throws and Dragon Rushes by animation code, a transformation.
// integrate.py publishes those exact counters, plus health and the
// fight clock, once a drawn frame. This poll never recounts anything,
// so what it says can't disagree with what the mission will decide.
//
// Sound-first. A counter speaks when it reaches a milestone worth
// hearing over the fight (every five of thirty hits, each throw,
// each guard/dodge/teleport because those are the whole mission),
// health conditions speak when they cross the line that decides
// them, and a clock speaks at a minute and at thirty seconds with the
// progress attached. Everything else is on R3, which reads the whole
// condition with health and time, in the fight or in pause. The
// original reader's tones and callouts run untouched underneath;
// these lines queue instead of interrupting them.
//
// What can't be tracked, plainly: trainings 3, 5, 7 and 10 aren't
// ported at all (the map says why), Training No.6's "only Ki counts"
// is a damage rule rather than a counter (basic hits land at a
// quarter damage, so progress is the opponent's health), and the
// ring-out mission has no counter to follow. Rank counters (best
// combo, Ki charge) exist in the watcher but they're scoring, not
// the condition, so they stay off the speaker.
struct IwCombat {
  int mission = 0, iw = 0, hits = 0, hits_meta = 0, no_attack = 0, ki_only = 0;
  int health_min = 0, c[3] = {0, 0, 0}, trained = 0, transformed = 0;
  int state = 0, hp[2] = {0, 0}, hp_max[2] = {0, 0}, seconds = -1;
  int64_t ms = 0;
};
std::mutex g_iw_combat_mu;
IwCombat g_iw_combat_latest;

bool CurrentIwCombat(IwCombat* out) {
  std::lock_guard<std::mutex> lk(g_iw_combat_mu);
  if (!g_iw_combat_latest.mission ||
      dbz3::hub::ClockMs() - g_iw_combat_latest.ms > 700)
    return false;
  *out = g_iw_combat_latest;
  return true;
}

int IwPct(int v, int max) { return max > 0 ? (v * 100 + max / 2) / max : 0; }
std::string IwMissionName(int n) {
  std::string s = n > 96 ? "Battle " + std::to_string(n - 96) : "Mission " + std::to_string(n);
  const std::string& t = IwText("title_" + std::to_string(n));
  if (!t.empty()) s += ", " + t;
  return s;
}
std::string IwTimeLeft(int s) {
  if (s < 0) return "No time limit";
  if (s < 60) return std::to_string(s) + " seconds left";
  return std::to_string(s / 60) + (s / 60 == 1 ? " minute " : " minutes ") +
         std::to_string(s % 60) + " seconds left";
}
// The condition itself, short enough to ride on a clock warning.
std::string IwProgressShort(const IwCombat& c) {
  if (c.hits_meta > 0)
    return std::to_string(std::min(c.hits, c.hits_meta)) + " of " +
           std::to_string(c.hits_meta) + " basic hits";
  if (c.iw == 4)
    return "guard " + std::to_string(std::min(c.c[0], 5)) + " of 5, dodge " +
           std::to_string(std::min(c.c[1], 5)) + " of 5, teleport " +
           std::to_string(std::min(c.c[2], 5)) + " of 5";
  if (c.iw == 5) return std::to_string(std::min(c.trained, 3)) + " of 3 throws";
  if (c.iw == 6) return std::to_string(std::min(c.trained, 3)) + " of 3 Dragon Rushes";
  if (c.iw == 3)
    return c.transformed ? "transformed; win by knockout"
                         : "not transformed yet; transform, then win by knockout";
  if (c.no_attack)
    return "don't attack; finish with " + std::to_string(c.health_min) +
           " health or more, and you have " + std::to_string(std::max(c.hp[0], 0));
  if (c.iw == 1)
    return "knock your opponent out, or last the clock with " +
           std::to_string(c.health_min) + " health or more; you have " +
           std::to_string(std::max(c.hp[0], 0));
  if (c.iw == 2) return "let your opponent win by ring-out";
  if (c.ki_only)
    return "only Ki blasts and Super or Ultimate attacks really count; opponent at " +
           std::to_string(IwPct(c.hp[1], c.hp_max[1])) + " percent";
  return "opponent at " + std::to_string(IwPct(c.hp[1], c.hp_max[1])) + " percent";
}
std::string IwCombatStatus(const IwCombat& c) {
  return IwMissionName(c.mission) + ". " + Sentence(IwProgressShort(c)) + " " +
         IwTimeLeft(c.seconds) + ". You: health " +
         std::to_string(IwPct(c.hp[0], c.hp_max[0])) + " percent (" +
         std::to_string(std::max(c.hp[0], 0)) + "). Opponent: health " +
         std::to_string(IwPct(c.hp[1], c.hp_max[1])) + " percent.";
}

IwCombat g_iw_combat_seen;
bool g_iw_combat_active = false;
bool g_iw_combat_hinted = false;
int g_iw_foe_band = 2, g_iw_clock_band = 3;
bool g_iw_health_failed = false, g_iw_attacked = false;

void IwCombatPoll() {
  if (!game_has_focus()) return;
  IwCombat c;
  if (!CurrentIwCombat(&c)) {
    g_iw_combat_active = false;
    return;
  }
  if (c.state != 4) return;  // READY and the intros belong to the game
  auto say = [](const std::string& s) { speak_utf8(s.c_str(), 0); };
  if (!g_iw_combat_active || c.mission != g_iw_combat_seen.mission) {
    g_iw_combat_active = true;
    g_iw_combat_seen = c;
    g_iw_foe_band = IwPct(c.hp[1], c.hp_max[1]) > 50 ? 2 : IwPct(c.hp[1], c.hp_max[1]) > 25 ? 1 : 0;
    g_iw_clock_band = c.seconds > 60 ? 3 : c.seconds > 30 ? 2 : c.seconds > 10 ? 1 : 0;
    g_iw_health_failed = false;
    g_iw_attacked = false;
    if (!g_iw_combat_hinted) {
      g_iw_combat_hinted = true;
      say("R3 reads mission progress, in the fight or in pause.");
    }
    return;
  }
  const IwCombat& p = g_iw_combat_seen;
  // Counters the mission is judged by.
  if (c.hits_meta > 0 && c.hits != p.hits) {
    const int h = std::min(c.hits, c.hits_meta);
    if (h >= c.hits_meta) say("All " + std::to_string(c.hits_meta) + " hits. Mission complete.");
    else if (h % 5 == 0 && h / 5 != std::min(p.hits, c.hits_meta) / 5)
      say(std::to_string(h) + " of " + std::to_string(c.hits_meta) + " hits" +
          (c.hits_meta - h == 5 ? ", five to go." : "."));
    else if (h / 5 != std::min(p.hits, c.hits_meta) / 5)  // a combo jumped past a milestone
      say(std::to_string(h) + " of " + std::to_string(c.hits_meta) + " hits.");
  }
  if (c.iw == 4) {
    static const char* const kWhat[3] = {"Guard", "Dodge", "Teleport"};
    for (int k = 0; k < 3; ++k) {
      if (c.c[k] == p.c[k] || c.c[k] > 5) continue;
      if (c.c[k] >= 5) {
        const bool all = c.c[0] >= 5 && c.c[1] >= 5 && c.c[2] >= 5;
        say(std::string(kWhat[k]) + "s done." +
            (all ? " Mission complete." : " " + Sentence(IwProgressShort(c))));
      } else {
        say(std::string(kWhat[k]) + " " + std::to_string(c.c[k]) + " of 5.");
      }
    }
  }
  if ((c.iw == 5 || c.iw == 6) && c.trained != p.trained && c.trained <= 3)
    say(std::string(c.iw == 5 ? "Throw " : "Dragon Rush ") + std::to_string(c.trained) +
        " of 3" + (c.trained >= 3 ? ". Mission complete." : "."));
  if (c.iw == 3 && c.transformed && !p.transformed)
    say("Transformed. Now win by knockout.");
  if (c.no_attack && c.hits > 0 && !g_iw_attacked) {
    g_iw_attacked = true;
    say("You attacked. This mission can't pass now.");
  }
  // Health lines that decide Endure and Fight, once, when they cross.
  if ((c.no_attack || c.iw == 1) && c.health_min > 0 && c.hp[0] < c.health_min &&
      !g_iw_health_failed && c.hp[0] > 0) {
    g_iw_health_failed = true;
    say(c.no_attack ? "Health below " + std::to_string(c.health_min) +
                          ". This attempt can't pass; pause and retry when you're ready."
                    : "Health below " + std::to_string(c.health_min) +
                          ". Lasting the clock won't count now; you have to win the fight.");
  }
  // Knockout progress is the opponent's health. Half and low, like
  // the reader's own warnings for yours, and not in missions where
  // hurting them isn't the point.
  if (!c.no_attack && c.iw != 2 && c.iw != 4 && c.iw != 5 && c.iw != 6 && !c.hits_meta) {
    const int pct = IwPct(c.hp[1], c.hp_max[1]);
    const int band = pct > 50 ? 2 : pct > 25 ? 1 : 0;
    if (band < g_iw_foe_band && c.hp[1] > 0)
      say(band == 1 ? "Opponent below half health."
                    : "Opponent low, " + std::to_string(pct) + " percent.");
    g_iw_foe_band = std::min(g_iw_foe_band, band);
  }
  // The clock, with the progress attached so the warning is useful.
  if (c.seconds >= 0) {
    const int band = c.seconds > 60 ? 3 : c.seconds > 30 ? 2 : c.seconds > 10 ? 1 : 0;
    if (band < g_iw_clock_band && band >= 1)
      say(std::string(band == 2 ? "One minute left. " : "Thirty seconds left. ") +
          Sentence(IwProgressShort(c)));
    else if (band < g_iw_clock_band && (c.no_attack || c.iw == 1))
      say("Ten seconds.");
    g_iw_clock_band = std::min(g_iw_clock_band, band);
  }
  g_iw_combat_seen = c;
}

// ---- Legend of Hercule points, in the fight ----
//
// The fight itself is Budokai 3's, so the original reader already
// carries it: distance tone, health, Ready/Fight/KO. What only this
// mode has is the points ring Budokai 1 drew over the fight (HIT,
// THROW, ESCAPE... and a running total), which pasarela.cpp keeps in
// g_puntos_vivo and reports here once a drawn frame with the
// challenger, health and the clock. Sound-first: the events
// themselves stay off the speaker, because they'd talk over the
// fight callouts every few seconds. The reader names the challenger
// once when the fight starts (the first fight has no board before it,
// and the five Cell Jrs. run back to back), warns at thirty and ten
// seconds, and leaves the rest to R3.
struct HerculeCombat {
  long long fight = 0;
  int challenger = 0, vez = 0, cantidad = 1, points = 0, total = 0;
  std::string name;
  int state = 0, hp[2] = {0, 0}, hp_max[2] = {0, 0}, seconds = -1;
  int64_t ms = 0;
};
std::mutex g_h_combat_mu;
HerculeCombat g_h_combat_latest;
// Heartbeat from pasarela's Panel whenever the legend is in any
// phase, scenes included. Measured on the emulator: the Cell Games
// scenes before the first fight park the native main menu between
// battle tasks, and with no mode screen or combat frame recent the
// row leaked "Dragon Universe, 1 of 6" twice. The mode being active
// at all is the honest ownership signal; quitting clears the phase,
// so the menu row speaks again as soon as the heartbeat expires.
std::atomic<int64_t> g_h_active_ms{0};
// A Dragon World or Babidi trial fight in progress. The board isn't
// drawn during a fight, so its heartbeat expires, and measured on
// the emulator the parked native menu leaked "Battle Again?" and
// "Dragon Universe, 1 of 6" before the board reclaimed the screen.
// The battle card (or the ship's stage choice) sets this; any other
// board or ship screen clears it, so the menu is owned exactly for
// the fight and the gap after it.
std::atomic<bool> g_b2_fight{false};

bool CurrentHerculeCombat(HerculeCombat* out) {
  std::lock_guard<std::mutex> lk(g_h_combat_mu);
  if (!g_h_combat_latest.challenger ||
      dbz3::hub::ClockMs() - g_h_combat_latest.ms > 700)
    return false;
  *out = g_h_combat_latest;
  return true;
}
std::string HerculeWho(const HerculeCombat& c) {
  std::string s = "Challenger " + std::to_string(c.challenger) + " of 11: " + c.name;
  if (c.cantidad > 1)
    s += ", " + std::to_string(c.vez + 1) + " of " + std::to_string(c.cantidad) + " in a row";
  return s;
}
std::string HerculeCombatStatus(const HerculeCombat& c) {
  return HerculeWho(c) + ". " + std::to_string(c.points) +
         " points in this fight so far; the legend keeps half of the final score. Total before "
         "this fight " +
         std::to_string(c.total) + " points. " + IwTimeLeft(c.seconds) +
         ". You: health " + std::to_string(IwPct(c.hp[0], c.hp_max[0])) + " percent (" +
         std::to_string(std::max(c.hp[0], 0)) + "). Opponent: health " +
         std::to_string(IwPct(c.hp[1], c.hp_max[1])) + " percent.";
}
long long g_h_fight_seen = 0;
int g_h_clock_band = 3;
bool g_h_hinted = false;
void HerculeCombatPoll() {
  if (!game_has_focus()) return;
  HerculeCombat c;
  if (!CurrentHerculeCombat(&c)) return;
  auto say = [](const std::string& s) { speak_utf8(s.c_str(), 0); };
  if (c.fight != g_h_fight_seen) {
    g_h_fight_seen = c.fight;
    g_h_clock_band = c.seconds > 30 ? 3 : c.seconds > 10 ? 2 : 1;
    say(HerculeWho(c) + "." +
        (g_h_hinted ? "" : " R3 reads your points, health and the clock."));
    g_h_hinted = true;
    return;
  }
  if (c.state != 4 || c.seconds < 0) return;
  const int band = c.seconds > 30 ? 3 : c.seconds > 10 ? 2 : 1;
  if (band < g_h_clock_band)
    say(std::string(band == 2 ? "Thirty seconds left. " : "Ten seconds. ") +
        std::to_string(c.points) + " points so far.");
  g_h_clock_band = std::min(g_h_clock_band, band);
}

// R3 while a host screen has the controller. The panels read the UI
// pad directly and block the guest's, so the original reader never
// sees the press -- measured on the emulator, where R3 in Tag Team
// and in a help panel did nothing at all. Read the same UI pad the
// panels read, the same deferred way, and only act when a help panel
// or a host panel is actually up; everywhere else the reader's own
// R3 handling stays exactly as it was.
void HostR3Poll() {
  static std::atomic<uint16_t> pad{0};
  static std::atomic<bool> pending{false};
  static uint16_t last = 0;
  if (!pending.exchange(true)) {
    dbz3::launcher::DeferUi([] {
      uint16_t b = 0;
      if (auto* rt = rex::Runtime::instance()) {
        if (auto* in = static_cast<rex::input::InputSystem*>(rt->input_system())) {
          rex::input::X_INPUT_STATE st = {};
          if (in->GetStateForUI(0, &st) == 0) b = static_cast<uint16_t>(st.gamepad.buttons);
        }
      }
      pad = b;
      pending = false;
    });
  }
  const uint16_t b = pad.load();
  const uint16_t pressed = b & ~last;
  last = b;
  if (!(pressed & 0x0080)) return;  // R3
  Panel p;
  IwScreen iw;
  if (g_tutorial_open || CurrentIw(&iw) || CurrentPanel(&p)) access_hub_read_current();
}

void PanelPoll() {
  if (!game_has_focus()) return;
  if (IwScreen iw; CurrentIw(&iw)) return;  // the IW screens speak for themselves
  Panel p;
  if (!CurrentPanel(&p)) {
    g_panel_have_announced = false;
    g_panel_pending_sig.clear();
    if (g_mode_pending_entry >= 0 && dbz3::hub::ClockMs() - g_mode_pending_since > 900) {
      const int e = g_mode_pending_entry;
      g_mode_pending_entry = -1;
      SpeakHub(HubModeText(e, true));
    }
    return;
  }
  const std::string sig = PanelSignature(p);
  if (g_panel_have_announced && sig == PanelSignature(g_panel_announced)) {
    g_panel_pending_sig.clear();
    g_mode_pending_entry = -1;
    return;
  }
  // Let a screen settle before speaking it: entries animate, bubbles
  // fill in a frame after the cursor moves, and a fast scroll should
  // coalesce into where the player stopped.
  const int64_t now = dbz3::hub::ClockMs();
  if (sig != g_panel_pending_sig) {
    g_panel_pending_sig = sig;
    g_panel_pending_since = now;
    return;
  }
  if (now - g_panel_pending_since < 160) return;
  g_panel_pending_sig.clear();
  g_mode_pending_entry = -1;

  std::string s;
  auto add = [&](const std::string& part) {
    if (part.empty()) return;
    if (!s.empty()) s += " ";
    s += Sentence(part);
  };
  const bool fresh = !g_panel_have_announced || PanelKey(p) != PanelKey(g_panel_announced);
  if (fresh) {
    add(p.title);
    for (const PanelItem* i : SelectedItems(p)) add(ItemText(p, *i, true));
    add(TeamsText(p));
    add(p.bubble);
    const std::string h = HelpText(p);
    if (!h.empty()) add("Controls. " + h);
    if (p.items.size() > SelectedItems(p).size()) add("R3 reads the whole screen");
  } else {
    std::vector<std::string> before;
    for (const PanelItem* i : SelectedItems(g_panel_announced))
      before.push_back(i->text + (i->disabled ? "!" : ""));
    int spoken = 0;
    for (const PanelItem* i : SelectedItems(p)) {
      const std::string k = i->text + (i->disabled ? "!" : "");
      auto it = std::find(before.begin(), before.end(), k);
      if (it != before.end()) {
        before.erase(it);
        continue;
      }
      add(ItemText(p, *i, true));
      ++spoken;
    }
    if (TeamsText(p) != TeamsText(g_panel_announced)) add(TeamsText(p));
    if (p.bubble != g_panel_announced.bubble) add(p.bubble);
    if (HelpText(p) != HelpText(g_panel_announced) && !HelpText(p).empty())
      add("Controls. " + HelpText(p));
    if (s.empty() && spoken == 0) {
      // Something unselected changed, or a selection only went away.
      // Say where the cursor is rather than nothing.
      for (const PanelItem* i : SelectedItems(p)) add(ItemText(p, *i, true));
    }
  }
  g_panel_announced = p;
  g_panel_have_announced = true;
  if (!s.empty()) SpeakHub(s);
}

void HubPoll() {
  using namespace dbz3::hub;
  if (!game_has_focus()) return;
  const uint16_t pad = g_pad_buttons;
  const uint16_t pressed = pad & ~g_hub_prev_pad;
  g_hub_prev_pad = pad;
  // Help first, always: while a panel is up it has the controller, so
  // nothing underneath it gets announced, however the menu state moves.
  if (TutorialPoll()) return;
  const View v = Snapshot();
  if (!v.menu) {
    g_hub_open_since = 0;
    // Snapshot calls the menu gone after 200 ms without a frame. Give
    // fades, loading and a resume a second before forgetting where we
    // were, so returning doesn't re-announce a screen that never left.
    if (g_hub_state == kHubNone) { g_hub_owns = false; MaybeSpeakHelpClosedAlone(); return; }
    const int64_t now = ClockMs();
    if (!g_hub_missing_since) g_hub_missing_since = now;
    if (now - g_hub_missing_since > 1000) {
      g_hub_state = kHubNone; g_hub_cursor = -1; g_hub_owns = false; g_hub_missing_since = 0;
    }
    MaybeSpeakHelpClosedAlone();
    return;
  }
  g_hub_missing_since = 0;
  g_hub_rows = v.rows > 0 ? v.rows : g_hub_rows;
  g_hub_owns = v.row_focus || v.open || v.leaving || v.fade != Fade::kNone;

  if (v.other || v.leaving) {
    g_hub_open_since = 0;
    // A mode launched from the HUB: its own panel is over the menu, or the
    // menu is on its way to a battle. Name it once; the panels' private
    // cursors are a separate accessibility pass. Their first-visit help
    // panels do speak, though, because TutorialPoll runs before this --
    // if one was already up, this transition waits for it to close and
    // then carries the "Help closed." prefix.
    if (g_hub_state == kHubOpen) {
      g_hub_state = kHubMode;
      g_hub_cursor = v.cursor;
      // Don't name it yet. The mode's own screen usually appears
      // within a frame or two and speaks for itself, which is worth
      // far more than its name; PanelPoll falls back to naming it if
      // nothing readable shows up.
      g_mode_pending_entry = v.cursor;
      g_mode_pending_since = ClockMs();
      g_panel_have_announced = false;
    } else if (g_help_closed_pending && g_hub_state == kHubMode && g_hub_cursor >= 0 &&
               g_mode_pending_entry < 0) {
      // Help closed over a mode whose screen was already announced.
      // The panel underneath hasn't changed, so PanelPoll would stay
      // quiet; re-announce it fresh, carrying the "Help closed."
      // prefix, by forgetting what we last said.
      g_panel_have_announced = false;
      g_panel_pending_sig.clear();
      g_mode_pending_entry = g_hub_cursor;
      g_mode_pending_since = ClockMs();
    } else if (g_mode_pending_entry < 0) {
      MaybeSpeakHelpClosedAlone();
    }
    return;
  }
  // Wait for the menu's own entry animation to settle (state 3 is active),
  // so we announce the screen the player can actually act on.
  if (v.fade != Fade::kNone || v.state != 3) {
    g_hub_open_since = 0;
    MaybeSpeakHelpClosedAlone();
    return;
  }

  if (v.open) {
    if (g_hub_state != kHubOpen) {
      // There's a race on the first visit. The fade ends in the menu
      // state this poll reads, and hub_panel.cpp only calls
      // tutorial::Mostrar("hub") on its next draw, so this thread can
      // see a settled, panel-free HUB for a frame or two and announce
      // the menu a moment before the help takes the controller. Require
      // the open HUB to look settled for 300 ms before announcing it;
      // TutorialPoll runs first every 16 ms, so a panel that appears in
      // that window wins. A plain delay, not a wait for a panel, because
      // tutorials can be switched off by cvar or already seen, and then
      // the HUB simply announces 300 ms late. Coming back from a panel
      // that just closed skips the delay: that panel was the thing we
      // were waiting for, and it's marked seen now.
      const int64_t now = ClockMs();
      if (!g_hub_open_since) g_hub_open_since = now;
      if (!g_help_closed_pending && now - g_hub_open_since < 300) return;
      g_hub_state = kHubOpen;
      g_hub_cursor = v.cursor;
      int vis[kMaxEntries];
      const int n = VisibleEntries(vis);
      std::string s = "HUB. " + std::to_string(n) + " modes";
      if (n > kPerPage)
        s += ", " + std::to_string((n + kPerPage - 1) / kPerPage) +
             " pages; left and right change pages";
      s += ". B goes back. " + HubEntryText(v.cursor, true);
      SpeakHub(s);
    } else if (v.cursor != g_hub_cursor) {
      // A short settle, so the drawn bubble (records, wallet, campaign
      // progress) has caught up with the cursor and a fast scroll
      // coalesces into where the player stopped.
      static int pending = -1;
      static int64_t since = 0;
      if (pending != v.cursor) {
        pending = v.cursor;
        since = ClockMs();
        return;
      }
      if (ClockMs() - since < 130) return;
      pending = -1;
      g_hub_cursor = v.cursor;
      SpeakHub(HubEntryText(v.cursor, false));
    } else if (g_help_closed_pending) {
      // Help opened over a HUB we'd already announced and the cursor
      // hasn't moved. Say where the player is again anyway; otherwise
      // closing the panel would leave silence.
      SpeakHub(HubEntryText(v.cursor, false));
    } else if ((pressed & 0x1000) && !EntryReady(v.cursor)) {
      // A on a greyed-out entry changes nothing on screen; repeat why.
      SpeakHub(HubEntryText(v.cursor, false));
    }
  } else if (v.row_focus) {
    g_hub_open_since = 0;
    if (g_hub_state != kHubRow || g_help_closed_pending) {
      g_hub_state = kHubRow;
      g_hub_cursor = -1;
      SpeakHub(HubRowText());
    }
  } else {
    g_hub_open_since = 0;
    g_hub_state = kHubNone;
    g_hub_cursor = -1;
    // A native row: menus.c announces it right after this poll, and its
    // utterance can't carry our prefix. The timeout still says "Help
    // closed." a moment later rather than losing it.
    MaybeSpeakHelpClosedAlone();
  }
}

void PollThread(std::string mod_dir) {
  g_mod_dir = mod_dir;
  // Wait for the game itself: the guest base appears on the first frame.
  uint8_t* base = nullptr;
  for (int i = 0; i < 6000 && !base; i++) {  // up to 10 minutes of importing/loading
    base = g_dragonfury_guest_base.load(std::memory_order_acquire);
    if (!base) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  if (!base) {
    B3LOG("reader: the game never presented a guest base; reader not started");
    return;
  }
  access_set_guest_base(base);
  access_start_android(mod_dir.c_str());
  g_bind_tex = reinterpret_cast<B3Handler>(access_detour(0x82096FF0u));
  g_draw_sprite = reinterpret_cast<B3Handler>(access_detour(0x820959B0u));
  g_fight_msg = reinterpret_cast<B3Handler>(access_detour(0x820DEAC8u));
  B3LOG("reader hooks: bind %p sprite %p fightmsg %p", (void*)g_bind_tex,
        (void*)g_draw_sprite, (void*)g_fight_msg);
  g_started.store(true, std::memory_order_release);
  for (;;) {
    HubPoll();  // first: it tells menus.c when the HUB owns the main menu
    HostR3Poll();
    if (!g_tutorial_open) {
      IwPoll();     // Infinite World map/card/result, from their own state
      IwCombatPoll();  // condition counters, from the port's own judge
      HerculeCombatPoll();  // Legend of Hercule challenger and clock
      PanelPoll();  // host panels, unless help has the controller
    }
    access_poll_android();
    std::this_thread::sleep_for(std::chrono::milliseconds(16));
  }
}

}  // namespace


// menus.c asks these two (the only HUB changes in the reader core, added by
// the integration script): skip the native main-menu row while the HUB owns
// the screen, and let R3/F5 repeat the HUB selection with its rank.
extern "C" int access_hub_owns_main_menu(void) {
  if (g_tutorial_open || g_hub_owns || g_hub_state != kHubNone) return 1;
  // A mode screen drawn over the main menu owns it too. The HUB
  // snapshot goes missing during a Gateway fight, so by the defeat
  // panel the state above had forgotten the mode entirely and the
  // parked native cursor leaked "Dragon Universe, 1 of 6" around
  // it -- measured twice in the spike's log. A panel or an Infinite
  // World screen seen in the last moment is the real screen; the
  // native menu draws neither, and after quitting a mode its row
  // speaks as soon as the panel expires. The panel alone wasn't
  // enough, measured again in the full stage: quitting a fight
  // shows the parked native menu for a few seconds BEFORE the
  // defeat panel draws, and the row leaked in that gap. So a
  // Gateway fight also owns the menu for ninety seconds after its
  // last frame (a slow pause-menu quit outlasted twelve) -- every
  // road out of a fight goes through the result,
  // the defeat panel or the map, never straight to the native menu,
  // and if a future port changes that, the row just speaks late.
  IwScreen iw;
  Panel p;
  if (CurrentIw(&iw) || CurrentPanel(&p)) return 1;
  if (dbz3::hub::ClockMs() - g_h_active_ms.load() < 3000) return 1;
  if (g_b2_fight.load()) return 1;
  {
    std::lock_guard<std::mutex> lk(g_h_combat_mu);
    // Same grace for a Legend of Hercule fight: every road out goes
    // through the tally, the board or the defeat screen.
    if (g_h_combat_latest.challenger &&
        dbz3::hub::ClockMs() - g_h_combat_latest.ms < 90000)
      return 1;
  }
  std::lock_guard<std::mutex> lk(g_iw_combat_mu);
  return g_iw_combat_latest.mission &&
         dbz3::hub::ClockMs() - g_iw_combat_latest.ms < 90000;
}
extern "C" int access_hub_read_current(void) {
  // A help panel outranks everything underneath it here too, and this
  // asks the port fresh rather than trusting the poll's last sighting.
  if (const auto t = dbz3::ingame::tutorial::SnapshotForAccessibility(); t.open) {
    speak_utf8(TutorialText(t).c_str(), 1);
    return 1;
  }
  if (IwScreen iw; CurrentIw(&iw)) {
    speak_utf8((iw.full + IwControls(iw.kind)).c_str(), 1);
    return 1;
  }
  if (IwCombat c; CurrentIwCombat(&c)) {
    // R3 in a Gateway fight (or its pause): the whole condition.
    // L3 still describes distance, and the pause rows still speak as
    // the cursor moves, so nothing the player had is lost.
    speak_utf8(IwCombatStatus(c).c_str(), 1);
    return 1;
  }
  if (HerculeCombat c; CurrentHerculeCombat(&c)) {
    // R3 in a Legend of Hercule fight (or its pause): the points ring
    // the original drew over the fight, with health and the clock.
    speak_utf8(HerculeCombatStatus(c).c_str(), 1);
    return 1;
  }
  if (Panel p; CurrentPanel(&p)) {
    // R3/F5 on a host screen reads all of it, tables included.
    speak_utf8(PanelFullText(p).c_str(), 1);
    return 1;
  }
  if (g_hub_state == kHubRow) { speak_utf8(HubRowText().c_str(), 1); return 1; }
  if (g_hub_state == kHubOpen && g_hub_cursor >= 0) {
    speak_utf8(HubEntryText(g_hub_cursor, true).c_str(), 1); return 1;
  }
  if (g_hub_state == kHubMode && g_hub_cursor >= 0) {
    speak_utf8(HubModeText(g_hub_cursor, false).c_str(), 1);
    return 1;
  }
  return 0;
}


// ---- reporters the integration script adds to the shared drawing
// layer (and three screens that need a nudge of their own) ----
// Draw thread only; each call is a few string copies under a mutex,
// and nothing here touches what upstream draws.
extern "C" void b3access_report_text(int frame, float x, float y, float size, const char* text,
                                     int selected, int disabled) {
  if (!text || !*text) return;
  std::lock_guard<std::mutex> lk(g_panel_mu);
  PanelFrame(frame);
  std::string t = PanelClean(text);
  if (t.empty()) return;
  // Tag Team and Online report their rows themselves (pictures, and a
  // selected flag upstream clears on greyed rows), and then MenuText
  // reports the same row again when it draws text. Keep the first.
  for (const auto& i : g_panel_cur.items)
    if (i.text == t && std::abs(i.x - x) < 4.0f && std::abs(i.y - y) < 4.0f) return;
  g_panel_cur.items.push_back({t, x, y, size, selected != 0, disabled != 0});
}
extern "C" void b3access_report_title(int frame, const char* text) {
  if (!text || !*text) return;
  std::lock_guard<std::mutex> lk(g_panel_mu);
  PanelFrame(frame);
  g_panel_cur.title = PanelClean(text);
}
extern "C" void b3access_report_bubble(int frame, const char* text) {
  if (!text || !*text) return;  // the HUB draws an empty bubble under its own text
  std::lock_guard<std::mutex> lk(g_panel_mu);
  PanelFrame(frame);
  std::string t = PanelClean(text);
  if (!t.empty()) g_panel_cur.bubble = t;
}
extern "C" void b3access_report_help(int frame, const char* button, const char* text) {
  std::lock_guard<std::mutex> lk(g_panel_mu);
  PanelFrame(frame);
  auto item = std::make_pair(std::string(button ? button : ""), std::string(text ? text : ""));
  if (std::find(g_panel_cur.help.begin(), g_panel_cur.help.end(), item) == g_panel_cur.help.end())
    g_panel_cur.help.push_back(item);
}
extern "C" void b3access_report_team(int frame, int mirror, int slots, const char* names,
                                     int active, int done) {
  std::lock_guard<std::mutex> lk(g_panel_mu);
  PanelFrame(frame);
  g_panel_cur.teams.push_back({mirror != 0, active != 0, done != 0, slots, names ? names : ""});
}
extern "C" void b3access_report_highlight(int frame, float x0, float y0, float x1, float y1) {
  std::lock_guard<std::mutex> lk(g_panel_mu);
  PanelFrame(frame);
  g_panel_cur.rects.push_back({x0, y0, x1, y1});
}
extern "C" void b3access_report_hub_bubble(int entry, const char* title, const char* body,
                                           const char* marks) {
  std::lock_guard<std::mutex> lk(g_hub_bubble_mu);
  g_hub_bubble = {entry, title ? title : "", body ? body : "", marks ? marks : "",
                  dbz3::hub::ClockMs()};
}

extern "C" void b3access_report_iw(const char* kind, const char* signature, const char* entry,
                                   const char* change, const char* full) {
  const std::string k = kind ? kind : "";
  if (k == "b2_battle" || k == "b2_ship_stage") g_b2_fight = true;
  else if (k == "b2_board" || k == "b2_ship_result" || k == "b2_ship_mode" ||
           k == "b2_ship_trial" || k == "b2_stage" || k == "b2_result")
    g_b2_fight = false;
  std::lock_guard<std::mutex> lk(g_iw_mu);
  g_iw_latest = {kind ? kind : "",      signature ? signature : "", entry ? entry : "",
                 change ? change : "",  full ? full : "",           dbz3::hub::ClockMs()};
}

extern "C" const char* b3access_iw_text(const char* key) {
  return key ? IwText(key).c_str() : "";
}
extern "C" void b3access_report_iw_combat(int mission, int iw, int hits, int hits_meta,
                                          int no_attack, int ki_only, int health_min, int c0,
                                          int c1, int c2, int trained, int transformed,
                                          int state, int hp0, int hp0_max, int hp1, int hp1_max,
                                          int seconds) {
  std::lock_guard<std::mutex> lk(g_iw_combat_mu);
  g_iw_combat_latest = {mission, iw,       hits,    hits_meta, no_attack, ki_only,
                        health_min, {c0, c1, c2}, trained, transformed, state,
                        {hp0, hp1}, {hp0_max, hp1_max}, seconds, dbz3::hub::ClockMs()};
}

extern "C" void b3access_report_hercule_active(void) {
  g_h_active_ms = dbz3::hub::ClockMs();
}
extern "C" void b3access_report_hercule_combat(long long fight, int challenger, int vez,
                                               int cantidad, const char* name, int points,
                                               int total, int state, int hp0, int hp0_max,
                                               int hp1, int hp1_max, int seconds) {
  std::lock_guard<std::mutex> lk(g_h_combat_mu);
  g_h_combat_latest = {fight, challenger, vez, cantidad, points, total, name ? name : "",
                       state, {hp0, hp1}, {hp0_max, hp1_max}, seconds, dbz3::hub::ClockMs()};
}

// Called at the top of upstream's sub_82096FF0 hook in campaigns.cpp, so
// the reader sees the texture bind and the crash guard still runs after it.
void b3access_observe_bind(PPCContext& ctx, uint8_t* base) { Observe(g_bind_tex, ctx, base); }

REX_EXTERN(__imp__sub_820959B0);
REX_HOOK_RAW(sub_820959B0) {
  Observe(g_draw_sprite, ctx, base);
  __imp__sub_820959B0(ctx, base);
}

REX_EXTERN(__imp__sub_820DEAC8);
REX_HOOK_RAW(sub_820DEAC8) {
  Observe(g_fight_msg, ctx, base);
  __imp__sub_820DEAC8(ctx, base);
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
  g_vm = vm;
  return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL
Java_com_dfdx047_dragonfury_game_BudokaiAccess_nativeStart(JNIEnv* env, jclass cls,
                                                           jstring mod_dir) {
  static std::atomic<bool> once{false};
  if (once.exchange(true)) return;
  g_speech_class = static_cast<jclass>(env->NewGlobalRef(cls));
  g_on_speak = env->GetStaticMethodID(cls, "onSpeak", "(Ljava/lang/String;Z)V");
  if (!g_on_speak) {
    B3LOG("reader: BudokaiAccess.onSpeak not found; speech stays in logcat only");
    if (env->ExceptionCheck()) env->ExceptionClear();
  } else {
    access_speech_sink = SpeechSink;
  }
  // Emulator native bridge: Os.setenv on the x86 side is invisible to the
  // translated ARM libc, so the runtime fell back to /system/bin/arm64 and
  // aborted creating logs there. Only fill in what is missing; on a real
  // phone GameActivity has already set all of this, so nothing happens.
  if (!getenv("REX_APP_DIR")) {
    setenv("REX_APP_DIR", "/storage/emulated/0/Android/data/com.dfdx047.dragonfury/files", 0);
    setenv("REX_NATIVE_LIB_DIR", "/data/user/0/com.dfdx047.dragonfury/files/legacy-lib", 0);
    setenv("REX_DBZ3_SKIP_LAUNCHER", "true", 0);
    setenv("REX_QUICK_MENU_BUTTONS", "none", 0);
    setenv("REX_DBZ3_ASYNC_SHADERS", "false", 0);
    chdir("/storage/emulated/0/Android/data/com.dfdx047.dragonfury/files");
    B3LOG("reader: emulator env fallback applied");
  }
  const char* dir = env->GetStringUTFChars(mod_dir, nullptr);
  std::string copy = dir ? dir : "";
  if (dir) env->ReleaseStringUTFChars(mod_dir, dir);
  std::thread(PollThread, copy).detach();
}

// Reader commands from a physical keyboard, the PC mod's own keys
// (F2/F5/F6/F8/F11/F12, Page Up/Down). L3/R3 come from the guest pad
// state inside the reader; touch/controller combos for the rest are a
// design call that hasn't been made yet.
extern "C" JNIEXPORT void JNICALL
Java_com_dfdx047_dragonfury_game_BudokaiAccess_nativeKey(JNIEnv*, jclass, jint vk,
                                                         jboolean shift, jboolean ctrl) {
  if (g_started.load(std::memory_order_relaxed) && !g_access_disabled)
    game_key(vk, shift ? 1 : 0, ctrl ? 1 : 0);
}

extern "C" JNIEXPORT void JNICALL
Java_com_dfdx047_dragonfury_game_BudokaiAccess_nativeStopSpeech(JNIEnv*, jclass) {
  speech_stop();
}

// GameActivity onPause/onResume. The reader's poll thread outlives the
// activity's pause, so this flag is what actually stops tones and speech
// in the background; see game_has_focus() in platform_android.c.
extern "C" JNIEXPORT void JNICALL
Java_com_dfdx047_dragonfury_game_BudokaiAccess_nativeSetForeground(JNIEnv*, jclass,
                                                                    jboolean fg) {
  access_set_foreground(fg ? 1 : 0);
  // Settings may have changed the distance sound while we were away;
  // the reader only loaded it at init, so read the file again.
  if (fg && g_started.load(std::memory_order_relaxed)) fight_reload_distance();
}
