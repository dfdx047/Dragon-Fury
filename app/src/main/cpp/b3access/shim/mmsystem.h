/* waveOut surface for the reader's synthesized audio (fight.c).
 * The implementation in platform_android.c is a real AAudio sink:
 * waveOutWrite copies the buffer into the stream and blocks until there
 * is room, which is what paces the reader's audio thread. */
#pragma once
#include <windows.h>
typedef struct { uint16_t wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; uint16_t nBlockAlign, wBitsPerSample, cbSize; } WAVEFORMATEX;
typedef struct { LPSTR lpData; DWORD dwBufferLength, dwBytesRecorded; DWORD_PTR dwUser; DWORD dwFlags, dwLoops; void*lpNext; DWORD_PTR reserved; } WAVEHDR;
typedef void *HWAVEOUT;
typedef unsigned MMRESULT;
#define WAVE_FORMAT_PCM 1
#define WAVE_MAPPER ((unsigned)-1)
#define CALLBACK_EVENT 0x50000
#define MMSYSERR_NOERROR 0
#define WHDR_DONE 1
#define WHDR_PREPARED 2
MMRESULT waveOutOpen(HWAVEOUT*o,unsigned d,WAVEFORMATEX*f,DWORD_PTR cb,DWORD_PTR i,DWORD fl);
MMRESULT waveOutPrepareHeader(HWAVEOUT o,WAVEHDR*h,unsigned n);
MMRESULT waveOutUnprepareHeader(HWAVEOUT o,WAVEHDR*h,unsigned n);
MMRESULT waveOutWrite(HWAVEOUT o,WAVEHDR*h,unsigned n);
MMRESULT waveOutReset(HWAVEOUT o);
MMRESULT waveOutClose(HWAVEOUT o);
