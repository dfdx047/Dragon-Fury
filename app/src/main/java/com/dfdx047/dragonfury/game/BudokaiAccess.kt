package com.dfdx047.dragonfury.game

import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.ServiceConnection
import android.media.AudioAttributes
import android.speech.tts.TextToSpeech
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.SystemClock
import android.util.Log
import fyi.quin.backtalk.speech.ISpeechControl
import kotlin.math.ceil
import android.view.KeyEvent
import java.io.File
import java.util.Locale
import java.util.concurrent.atomic.AtomicLong

/**
 * BlindChallengerX's Budokai 3 Access reader (MIT), carried into Dragon
 * Fury for a Android integration.
 *
 * The reader itself is native code inside libgame_b3.so: it watches the
 * game's own texture binds, looks each text picture up in the OCR table
 * the author made from the disc (assets/b3access/text.tsv), polls menus,
 * fights and the Dragon Universe map, and synthesizes its own distance
 * tones. This object is only its voice and its switch.
 *
 * Speech goes through Android's TextToSpeech directly rather than an
 * accessibility announcement, because the reader's interrupt flag maps
 * exactly onto QUEUE_FLUSH versus QUEUE_ADD, and fight callouts can't
 * afford lines that arrive late or get dropped. Every line also lands in
 * logcat under the "b3access" tag as "SAY: ...", so a session can be
 * compared against what was actually heard.
 *
 * Controls, for now: L3 and R3 on a controller do what they do on PC
 * (describe / read or cycle), and a physical keyboard gets the PC mod's
 * own keys (F2 read screen, F5 read, F6 describe, F8 status, F11 debug
 * dump, F12 repeat, Shift+F12 button names, Shift+F6 distance sound,
 * Page Up/Down reader volume). Touch buttons or controller combos for
 * the rest are a design call that hasn't been made yet.
 */
object BudokaiAccess {
    private const val TAG = "b3access"
    private const val ASSET_DIR = "b3access"

    @Volatile private var tts: TextToSpeech? = null
    @Volatile private var ready = false
    private val pending = ArrayDeque<Pair<String, Boolean>>()
    private val utterance = AtomicLong()
    @Volatile private var appContext: Context? = null
    @Volatile private var voice = "google"
    @Volatile private var sandFly: ISpeechControl? = null
    @Volatile private var sandFlyBinding = false
    private val handler = Handler(Looper.getMainLooper())
    private val coalescer = SpeechCoalescer()
    private var flushScheduled = false
    private val sandFlyPending = ArrayDeque<Pair<String, Boolean>>()

    /**
     * Start the reader for this game session. Called from GameActivity
     * once the Budokai 3 library is loaded; the native side waits for the
     * game's first frame on its own thread, so this never blocks launch.
     */
    fun start(context: Context) {
        val dir = try {
            extractAssets(context)
        } catch (e: Exception) {
            Log.e(TAG, "reader data could not be extracted; reader not started", e)
            return
        }
        appContext = context.applicationContext
        voice = speechVoice(context)
        Log.i(TAG, "reader voice: $voice")
        if (voice == "sandfly") bindSandFly(context.applicationContext)
        initTts(context.applicationContext)
        try {
            // The C code appends file names to this, so it needs the slash.
            nativeStart(dir.absolutePath + "/")
        } catch (e: UnsatisfiedLinkError) {
            Log.e(TAG, "native reader not in this game library", e)
        }
    }

    private fun extractAssets(context: Context): File {
        val dir = File(context.filesDir, ASSET_DIR)
        dir.mkdirs()
        // text.tsv is the OCR table; fixes.tsv rides along for completeness
        // even though this version of the reader doesn't open it. Both are
        // rewritten when the packaged copy changes size, and the reader's
        // own small settings files (buttons.txt and friends) are left alone.
        for (name in listOf("text.tsv", "fixes.tsv", "LICENSE.txt")) {
            val out = File(dir, name)
            context.assets.open("$ASSET_DIR/$name").use { input ->
                val bytes = input.readBytes()
                if (!out.isFile || out.length() != bytes.size.toLong()) out.writeBytes(bytes)
            }
        }
        // The PS2 modes' text tables are optional: Infinite World's
        // titles, blurbs and guide lines (iw-text.tsv) and Legend of
        // Hercule's talks and warnings (hercule-text.tsv), OCR of
        // artwork from the player's own copies. A build without one
        // simply doesn't say those lines, so a missing asset isn't
        // an error.
        for (name in listOf("iw-text.tsv", "hercule-text.tsv", "b2-text.tsv")) {
            try {
                val out = File(dir, name)
                context.assets.open("$ASSET_DIR/$name").use { input ->
                    val bytes = input.readBytes()
                    if (!out.isFile || !out.readBytes().contentEquals(bytes)) out.writeBytes(bytes)
                }
            } catch (_: Exception) {
            }
        }
        // The reader is 1.0.11, whose default distance sound is the low
        // subtle hum. Seed the clearer steady tone once; Settings can
        // change it, and this never overwrites a user's choice.
        val dist = File(dir, "distance_sound.txt")
        if (!dist.isFile) dist.writeText("steady\n")
        Log.i(TAG, "reader data in $dir (text.tsv ${File(dir, "text.tsv").length()} bytes)")
        return dir
    }

    private fun initTts(context: Context) {
        if (tts != null) return
        tts = TextToSpeech(context) { status ->
            val engine = tts
            if (status != TextToSpeech.SUCCESS || engine == null) {
                Log.e(TAG, "TextToSpeech init failed ($status); reader lines stay in logcat")
                return@TextToSpeech
            }
            // The reader speaks English (the OCR table is the USA disc), so
            // ask for English even when the phone is set to something else.
            val lang = engine.setLanguage(Locale.US)
            if (lang == TextToSpeech.LANG_MISSING_DATA || lang == TextToSpeech.LANG_NOT_SUPPORTED) {
                Log.w(TAG, "TextToSpeech has no US English ($lang); using its default voice")
                engine.language = Locale.getDefault()
            }
            engine.setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_ASSISTANCE_ACCESSIBILITY)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH)
                    .build()
            )
            Log.i(TAG, "TextToSpeech ready: engine ${engine.defaultEngine}, voice ${engine.voice?.name}")
            synchronized(pending) {
                ready = true
                while (pending.isNotEmpty()) {
                    val (text, interrupt) = pending.removeFirst()
                    speakNow(engine, text, interrupt)
                }
            }
        }
    }

    /** Called from native code for every reader line. Empty means stop. */
    @JvmStatic
    fun onSpeak(text: String, interrupt: Boolean) {
        val engine = tts
        if (text.isEmpty()) {
            engine?.stop()
            try { sandFly?.stop() } catch (_: Exception) { }
            coalescer.clearPending()
            synchronized(sandFlyPending) { sandFlyPending.clear() }
            synchronized(pending) { pending.clear() }
            return
        }
        if (voice == "sandfly") {
            val sf = sandFly
            if (sf == null) {
                // Binding takes a moment; keep the opening lines. If the
                // bind was refused outright, appContext fallback below has
                // already switched voice back to google.
                synchronized(sandFlyPending) {
                    if (interrupt) sandFlyPending.clear()
                    if (sandFlyPending.size < 32) sandFlyPending.addLast(text to interrupt)
                }
                appContext?.let { bindSandFly(it) }
                return
            }
            submitSandFly(text, interrupt)
            return
        }
        synchronized(pending) {
            if (!ready || engine == null) {
                // The engine takes a moment; keep the first lines rather
                // than losing the opening menu. An interrupting line
                // replaces what's waiting, same as QUEUE_FLUSH would.
                if (interrupt) pending.clear()
                if (pending.size < 32) pending.addLast(text to interrupt)
                return
            }
        }
        if (engine != null) speakNow(engine, text, interrupt)
    }

    private fun speakNow(engine: TextToSpeech, text: String, interrupt: Boolean) {
        val mode = if (interrupt) TextToSpeech.QUEUE_FLUSH else TextToSpeech.QUEUE_ADD
        engine.speak(text, mode, null, "b3-${utterance.incrementAndGet()}")
    }

    /**
     * The fight distance sound, in the reader's own distance_sound.txt
     * ("steady", "subtle" or "off"). The PC mod cycles it with Shift+F6;
     * on the phone there's no keyboard with a controller attached, so Settings
     * writes the same file. A missing file reads as "steady", because
     * that's what extractAssets seeds on first start — the UI never shows
     * a value the game won't actually use.
     */
    fun distanceSound(context: Context): String {
        val f = File(File(context.filesDir, ASSET_DIR), "distance_sound.txt")
        val v = try { f.readText().trim().lowercase() } catch (_: Exception) { "" }
        return if (v in listOf("steady", "subtle", "off")) v else "steady"
    }

    fun setDistanceSound(context: Context, value: String) {
        if (value !in listOf("steady", "subtle", "off")) return
        val dir = File(context.filesDir, ASSET_DIR); dir.mkdirs()
        // The reader reloads this file whenever the game comes back to
        // the foreground, so a change here doesn't wait for a full
        // restart. Writing the file also means the seed-once logic in
        // extractAssets leaves it alone from here on.
        File(dir, "distance_sound.txt").writeText(value + "\n")
        Log.i(TAG, "distance sound set to $value")
    }

    fun stopSpeech() {
        tts?.stop()
        try { sandFly?.stop() } catch (_: Exception) { }
        coalescer.clearPending()
        try { nativeSetForeground(false) } catch (_: UnsatisfiedLinkError) { }
    }

    /** GameActivity.onResume: tones and speech come back on the next poll. */
    fun resume() {
        try { nativeSetForeground(true) } catch (_: UnsatisfiedLinkError) { }
    }

    /**
     * The PC mod's keyboard commands. Returns true when the key was the
     * reader's, so GameActivity can keep it from the game.
     */
    fun handleKey(event: KeyEvent): Boolean {
        val vk = when (event.keyCode) {
            KeyEvent.KEYCODE_F2 -> 0x71
            KeyEvent.KEYCODE_F5 -> 0x74
            KeyEvent.KEYCODE_F6 -> 0x75
            KeyEvent.KEYCODE_F8 -> 0x77
            KeyEvent.KEYCODE_F11 -> 0x7A
            KeyEvent.KEYCODE_F12 -> 0x7B
            KeyEvent.KEYCODE_PAGE_UP -> 0x21
            KeyEvent.KEYCODE_PAGE_DOWN -> 0x22
            else -> return false
        }
        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
            // One line per reader key, so a session can tell "the key
            // never arrived" from "the reader had nothing to say".
            Log.i(TAG, "reader key ${event.keyCode} -> vk $vk")
            try {
                nativeKey(vk, event.isShiftPressed, event.isCtrlPressed)
            } catch (_: UnsatisfiedLinkError) {
            }
        }
        return true
    }


    /**
     * Reader voice: "google" (Android TextToSpeech, the default) or
     * "sandfly" (SandFly's documented speech API, docs/speech-api.md in
     * aaron-gh/SandFly — the ISpeechControl AIDL service, so lines come
     * out in the user's own SandFly voice, rate and pitch).
     *
     * SandFly rate-limits other apps to a burst of 5 utterances, then
     * about one a second, dropping the rest without telling us. A game
     * reader can burst harder than that — fast menu moves especially —
     * so SpeechCoalescer mirrors that budget (same approach as
     * VoxDeck's router): interrupting lines keep only the latest,
     * queued lines join into one utterance, and nothing is silently
     * dropped on SandFly's floor. The cost is honest: in a sustained
     * burst a line can arrive up to about a second late, which Google
     * TTS never does. That's why this is a choice, not a replacement.
     */
    fun speechVoice(context: Context): String {
        val f = File(File(context.filesDir, ASSET_DIR), "speech_voice.txt")
        val v = try { f.readText().trim().lowercase() } catch (_: Exception) { "" }
        return if (v == "sandfly") "sandfly" else "google"
    }

    fun setSpeechVoice(context: Context, value: String) {
        if (value !in listOf("google", "sandfly")) return
        val dir = File(context.filesDir, ASSET_DIR); dir.mkdirs()
        File(dir, "speech_voice.txt").writeText(value + "\n")
        Log.i(TAG, "reader voice set to $value")
        if (value == "sandfly") {
            // Speak one test line now. If the user hasn't allowed this app
            // yet, this request is what makes SandFly post its Allow
            // notification (Apps > Let other apps speak must be on);
            // if he has, he hears the voice he'll get in the game.
            appContext = context.applicationContext
            synchronized(sandFlyPending) {
                sandFlyPending.addLast("Budokai 3 Access will speak through SandFly." to true)
            }
            if (sandFly != null) drainSandFly() else bindSandFly(context.applicationContext)
        }
    }

    private val sandFlyConnection = object : ServiceConnection {
        override fun onServiceConnected(name: ComponentName?, service: IBinder?) {
            sandFly = ISpeechControl.Stub.asInterface(service)
            sandFlyBinding = false
            Log.i(TAG, "SandFly speech service connected")
            drainSandFly()
        }
        override fun onServiceDisconnected(name: ComponentName?) {
            sandFly = null; sandFlyBinding = false
            Log.w(TAG, "SandFly speech service disconnected")
        }
    }

    private fun bindSandFly(context: Context) {
        if (sandFly != null || sandFlyBinding) return
        sandFlyBinding = true
        val intent = Intent("fyi.quin.backtalk.action.SPEECH_CONTROL")
            .setPackage("io.github.aaron_gh.sandfly")
        val ok = try {
            context.bindService(intent, sandFlyConnection, Context.BIND_AUTO_CREATE)
        } catch (e: Exception) { Log.w(TAG, "SandFly bind failed", e); false }
        if (!ok) {
            sandFlyBinding = false
            Log.w(TAG, "SandFly speech service not available; using Google TTS this session")
            // Never leave the reader silent because a service is missing.
            voice = "google"
            val waiting = synchronized(sandFlyPending) {
                val w = sandFlyPending.toList(); sandFlyPending.clear(); w
            }
            waiting.forEach { (t, i) -> onSpeak(t, i) }
        }
    }

    private fun drainSandFly() {
        val waiting = synchronized(sandFlyPending) {
            val w = sandFlyPending.toList(); sandFlyPending.clear(); w
        }
        waiting.forEach { (t, i) -> submitSandFly(t, i) }
    }

    private fun submitSandFly(text: String, interrupt: Boolean) {
        when (val a = coalescer.submit(text to interrupt, SystemClock.uptimeMillis())) {
            is SpeechCoalescer.Action.SpeakNow -> deliverSandFly(a.utterance)
            is SpeechCoalescer.Action.ScheduleFlush -> scheduleFlush(a.delayMs)
        }
    }

    private fun scheduleFlush(delayMs: Long) {
        synchronized(coalescer) { if (flushScheduled) return; flushScheduled = true }
        handler.postDelayed({
            synchronized(coalescer) { flushScheduled = false }
            when (val a = coalescer.flushIfReady(SystemClock.uptimeMillis())) {
                is SpeechCoalescer.Action.SpeakNow -> deliverSandFly(a.utterance)
                is SpeechCoalescer.Action.ScheduleFlush -> scheduleFlush(a.delayMs)
                null -> { }
            }
        }, delayMs)
    }

    private fun deliverSandFly(u: Pair<String, Boolean>) {
        try {
            // Rate, pitch and volume 1.0: the user's own SandFly settings.
            // SandFly won't tell us whether it was said (approval is theirs
            // to give in SandFly), so the log says "sent", not "spoken".
            sandFly?.speak(u.first, u.second, 1f, 1f, 1f)
            Log.i(TAG, "sent to SandFly${if (u.second) " (interrupt)" else ""}: ${u.first}")
        } catch (e: Exception) {
            Log.w(TAG, "SandFly speak failed; Google TTS for this line", e)
            sandFly = null
            tts?.let { speakNow(it, u.first, u.second) }
        }
    }

    /** Mirrors SandFly's SpeechControlPolicy.RateLimiter (burst 5, one
     *  per second) with a small safety margin, coalescing instead of
     *  dropping. Adapted from VoxDeck's SandFlySpeechCoalescer. */
    private class SpeechCoalescer {
        sealed class Action {
            data class SpeakNow(val utterance: Pair<String, Boolean>) : Action()
            data class ScheduleFlush(val delayMs: Long) : Action()
        }
        private var tokens = 5.0
        private var updatedMs = -1L
        private var pendingU: Pair<String, Boolean>? = null

        @Synchronized fun submit(u: Pair<String, Boolean>, nowMs: Long): Action {
            refill(nowMs)
            if (pendingU == null && tokens >= 1.0) { tokens -= 1.0; return Action.SpeakNow(u) }
            pendingU = merge(pendingU, u)
            return Action.ScheduleFlush(waitMs())
        }
        @Synchronized fun flushIfReady(nowMs: Long): Action? {
            val cur = pendingU ?: return null
            refill(nowMs)
            if (tokens >= 1.0) { tokens -= 1.0; pendingU = null; return Action.SpeakNow(cur) }
            return Action.ScheduleFlush(waitMs())
        }
        @Synchronized fun clearPending() { pendingU = null }
        private fun refill(nowMs: Long) {
            if (updatedMs < 0L) { updatedMs = nowMs; return }
            val e = (nowMs - updatedMs).coerceAtLeast(0L)
            if (e > 0L) { tokens = (tokens + e.toDouble() / 1035L).coerceAtMost(5.0); updatedMs = nowMs }
        }
        private fun waitMs() = ceil((1.0 - tokens).coerceAtLeast(0.0) * 1035L).toLong().coerceAtLeast(25L)
        private fun merge(existing: Pair<String, Boolean>?, incoming: Pair<String, Boolean>): Pair<String, Boolean> {
            if (existing == null || incoming.second) return incoming
            val sep = if (existing.first.lastOrNull() in listOf('.', '!', '?')) " " else ". "
            return (existing.first + sep + incoming.first) to existing.second
        }
    }

    @JvmStatic private external fun nativeStart(modDir: String)
    @JvmStatic private external fun nativeKey(vk: Int, shift: Boolean, ctrl: Boolean)
    @JvmStatic private external fun nativeStopSpeech()
    @JvmStatic private external fun nativeSetForeground(foreground: Boolean)
}
