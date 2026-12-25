/* Minimal Win32 shim for the Budokai 3 Access reader core (Dragon Fury).
 * Only what menus/fight/du/text/tasks/buttons/game actually use. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

typedef uint32_t DWORD;
typedef int32_t LONG;
typedef int64_t LONG64;
typedef int BOOL;
typedef void *HANDLE;
typedef void *LPVOID;
typedef char *LPSTR;
typedef uintptr_t DWORD_PTR;
typedef uintptr_t ULONG_PTR;
typedef pthread_mutex_t CRITICAL_SECTION;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define INFINITE 0xFFFFFFFFu
#define MAX_PATH 260
#define VK_F2 0x71
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define _strdup strdup
#define _byteswap_ulong __builtin_bswap32
#define _byteswap_ushort __builtin_bswap16

static inline DWORD GetTickCount(void){
  struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
  return (DWORD)(t.tv_sec*1000u + t.tv_nsec/1000000u);
}
static inline void Sleep(DWORD ms){ usleep(ms*1000u); }
static inline LONG InterlockedIncrement(volatile LONG*p){ return __sync_add_and_fetch(p,1); }
static inline LONG InterlockedDecrement(volatile LONG*p){ return __sync_sub_and_fetch(p,1); }
static inline LONG InterlockedExchange(volatile LONG*p,LONG v){ return __sync_lock_test_and_set(p,v); }
static inline void YieldProcessor(void){
#if defined(__aarch64__)
  __asm__ volatile("yield");
#else
  __asm__ volatile("pause");
#endif
}
static inline void InitializeCriticalSection(CRITICAL_SECTION*c){ pthread_mutex_init(c,NULL); }
static inline void DeleteCriticalSection(CRITICAL_SECTION*c){ pthread_mutex_destroy(c); }
static inline void EnterCriticalSection(CRITICAL_SECTION*c){ pthread_mutex_lock(c); }
static inline void LeaveCriticalSection(CRITICAL_SECTION*c){ pthread_mutex_unlock(c); }

/* wide paths: reader paths are ASCII in practice; convert codepoint-wise */
static inline char *shim_w2c(const wchar_t*w){ size_t n=wcslen(w); char*s=malloc(n*4+1); size_t o=0;
  for(size_t i=0;i<n;i++){ unsigned c=(unsigned)w[i];
    if(c<0x80) s[o++]=c;
    else if(c<0x800){ s[o++]=0xC0|(c>>6); s[o++]=0x80|(c&63); }
    else if(c<0x10000){ s[o++]=0xE0|(c>>12); s[o++]=0x80|((c>>6)&63); s[o++]=0x80|(c&63); }
    else { s[o++]=0xF0|(c>>18); s[o++]=0x80|((c>>12)&63); s[o++]=0x80|((c>>6)&63); s[o++]=0x80|(c&63); } }
  s[o]=0; return s; }
static inline FILE *_wfopen(const wchar_t*p,const wchar_t*m){ char*a=shim_w2c(p),*b=shim_w2c(m);
  FILE*f=fopen(a,b); free(a); free(b); return f; }
static inline wchar_t *_wcsdup(const wchar_t*w){ size_t n=(wcslen(w)+1)*sizeof(wchar_t); wchar_t*s=malloc(n); memcpy(s,w,n); return s; }
static inline int _wcsnicmp(const wchar_t*a,const wchar_t*b,size_t n){
  for(size_t i=0;i<n;i++){ wchar_t x=a[i],y=b[i];
    if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32;
    if(x!=y) return (int)x-(int)y; if(!x) return 0; } return 0; }

/* threads / events: enough for the audio thread */
typedef DWORD (*shim_thread_fn)(LPVOID);
struct shim_thread { shim_thread_fn fn; LPVOID arg; pthread_t t; };
static inline void *shim_thread_run(void*p){ struct shim_thread*s=p; s->fn(s->arg); return NULL; }
static inline HANDLE CreateThread(void*a,size_t b,shim_thread_fn fn,LPVOID arg,DWORD c,DWORD*d){
  (void)a;(void)b;(void)c;(void)d;
  struct shim_thread*s=malloc(sizeof *s); s->fn=fn; s->arg=arg;
  if(pthread_create(&s->t,NULL,shim_thread_run,s)) { free(s); return NULL; } return s; }
static inline HANDLE CreateEventW(void*a,BOOL b,BOOL c,const wchar_t*d){ (void)a;(void)b;(void)c;(void)d; return (HANDLE)1; }
static inline BOOL SetEvent(HANDLE h){ (void)h; return 1; }
static inline DWORD WaitForSingleObject(HANDLE h,DWORD ms){
  /* A thread handle: join it (the timeouts the reader passes are generous
   * shutdown waits). The dummy event handle: the audio thread waits on it
   * each pass, and the AAudio sink's blocking writes do the real pacing,
   * so this only needs to avoid a hot spin. */
  if(h && h!=(HANDLE)1){ struct shim_thread*s=h; pthread_join(s->t,NULL); return 0; }
  (void)ms; usleep(2000); return 0; }
static inline BOOL CloseHandle(HANDLE h){ (void)h; return 1; }
