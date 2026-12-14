/* v73: MP3 -> WAV (16 Bit PCM) ueber Windows Media Foundation (im System enthalten, kein Fremdprogramm).
   Nutzung: mp3wav.exe ein.mp3 aus.wav [Abtastrate]
   Bau: x86_64-w64-mingw32-gcc -O2 -o mp3wav.exe mp3wav.c -lmfplat -lmfreadwrite -lmfuuid -lole32 */
#define COBJMACROS
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <stdio.h>
#include <stdint.h>

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "mp3wav ein.mp3 aus.wav [rate]\n"); return 2; }
    UINT32 want_rate = argc > 3 ? (UINT32)atoi(argv[3]) : 0;
    wchar_t in[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, in, MAX_PATH);
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr) || FAILED(MFStartup(MF_VERSION, MFSTARTUP_FULL))) { fprintf(stderr, "MF-Start fehlgeschlagen\n"); return 1; }
    IMFAttributes *attr = NULL;
    MFCreateAttributes(&attr, 1);
    IMFAttributes_SetUINT32(attr, &MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
    IMFSourceReader *rd = NULL;
    hr = MFCreateSourceReaderFromURL(in, attr, &rd);
    if (FAILED(hr)) { fprintf(stderr, "Datei nicht lesbar (%08lx)\n", hr); return 1; }
    IMFSourceReader_SetStreamSelection(rd, MF_SOURCE_READER_ALL_STREAMS, FALSE);
    IMFSourceReader_SetStreamSelection(rd, MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    IMFMediaType *mt = NULL;
    MFCreateMediaType(&mt);
    IMFMediaType_SetGUID(mt, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    IMFMediaType_SetGUID(mt, &MF_MT_SUBTYPE, &MFAudioFormat_PCM);
    IMFMediaType_SetUINT32(mt, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    IMFMediaType_SetUINT32(mt, &MF_MT_AUDIO_NUM_CHANNELS, 2);
    if (want_rate) IMFMediaType_SetUINT32(mt, &MF_MT_AUDIO_SAMPLES_PER_SECOND, want_rate);
    hr = IMFSourceReader_SetCurrentMediaType(rd, MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, mt);
    if (FAILED(hr)) { fprintf(stderr, "PCM-Ausgabe nicht moeglich (%08lx)\n", hr); return 1; }
    IMFMediaType *cur = NULL;
    IMFSourceReader_GetCurrentMediaType(rd, MF_SOURCE_READER_FIRST_AUDIO_STREAM, &cur);
    UINT32 ch = 0, rate = 0, bits = 0;
    IMFMediaType_GetUINT32(cur, &MF_MT_AUDIO_NUM_CHANNELS, &ch);
    IMFMediaType_GetUINT32(cur, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);
    IMFMediaType_GetUINT32(cur, &MF_MT_AUDIO_BITS_PER_SAMPLE, &bits);
    FILE *f = fopen(argv[2], "wb");
    if (!f) return 1;
    fwrite("RIFF\0\0\0\0WAVEfmt ", 1, 16, f);
    put32(f, 16); put16(f, 1); put16(f, (uint16_t)ch); put32(f, rate); put32(f, rate * ch * bits / 8);
    put16(f, (uint16_t)(ch * bits / 8)); put16(f, (uint16_t)bits);
    fwrite("data\0\0\0\0", 1, 8, f);
    uint32_t total = 0;
    for (;;) {
        DWORD flags = 0;
        IMFSample *s = NULL;
        hr = IMFSourceReader_ReadSample(rd, MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, NULL, &flags, NULL, &s);
        if (FAILED(hr)) { fprintf(stderr, "Lesefehler %08lx\n", hr); break; }
        if (s) {
            IMFMediaBuffer *b = NULL;
            IMFSample_ConvertToContiguousBuffer(s, &b);
            BYTE *p; DWORD n;
            IMFMediaBuffer_Lock(b, &p, NULL, &n);
            fwrite(p, 1, n, f);
            total += n;
            IMFMediaBuffer_Unlock(b);
            IMFMediaBuffer_Release(b);
            IMFSample_Release(s);
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
    }
    fseek(f, 4, SEEK_SET); put32(f, 36 + total);
    fseek(f, 40, SEEK_SET); put32(f, total);
    fclose(f);
    printf("ok %u Kanaele, %u Hz, %u Bit, %u Bytes (%.1f s)\n", ch, rate, bits, total, total / (double)(rate * ch * bits / 8));
    MFShutdown();
    return 0;
}
