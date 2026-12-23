#pragma once
#ifdef _WIN32
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ks.h>
#include <ksmedia.h>
struct Loopback {
  ComPtr<IAudioClient> client;
  ComPtr<IAudioCaptureClient> capture;
  int channels = 0, rate = 0, pos = 0;
  bool floating = false;
  float samples[1024]{};
  bool start() {
    ComPtr<IMMDeviceEnumerator> en;
    ComPtr<IMMDevice> out;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, IID_PPV_ARGS(&en))) ||
        FAILED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &out)) ||
        FAILED(out->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                             (void **)client.GetAddressOf())))
      return false;
    WAVEFORMATEX *fmt = nullptr;
    if (FAILED(client->GetMixFormat(&fmt)))
      return false;
    channels = fmt->nChannels;
    rate = fmt->nSamplesPerSec;
    floating = fmt->wBitsPerSample == 32 &&
               (fmt->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
                (fmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                 ((WAVEFORMATEXTENSIBLE *)fmt)->SubFormat ==
                     KSDATAFORMAT_SUBTYPE_IEEE_FLOAT));
    bool ok = (floating || fmt->wBitsPerSample == 16) && channels &&
              SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                           AUDCLNT_STREAMFLAGS_LOOPBACK,
                                           2000000, 0, fmt, nullptr));
    CoTaskMemFree(fmt);
    return ok && SUCCEEDED(client->GetService(IID_PPV_ARGS(&capture))) &&
           SUCCEEDED(client->Start());
  }
  bool read() {
    UINT n = 0;
    BYTE *data;
    DWORD flags;
    for (int k = 0; k < 64; k++) {
      if (FAILED(capture->GetNextPacketSize(&n)))
        return false;
      if (!n)
        break;
      if (FAILED(capture->GetBuffer(&data, &n, &flags, nullptr, nullptr)))
        return false;
      for (UINT i = 0; i < n; ++i) {
        float a = 0;
        if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT))
          for (int j = 0; j < channels; j++) {
            int idx = i * channels + j;
            a += floating ? ((float *)data)[idx]
                          : ((short *)data)[idx] / 32768.f;
          }
        samples[pos++ & 1023] = a / channels;
        pos &= 1023;
      }
      capture->ReleaseBuffer(n);
    }
    for (int i = 0; i < 48; i++) {
      double a = 6.283185 * 50 * pow(280., i / 47.) / rate, cs = cos(a),
             sn = sin(a), re = 0, im = 0, x = 1, y = 0;
      for (int j = 0; j < 1024; j++) {
        double v = samples[(pos + j) & 1023] * (1 - abs(j - 512) / 512.);
        re += x * v;
        im += y * v;
        double nx = x * cs - y * sn;
        y = x * sn + y * cs;
        x = nx;
      }
      spectrum[i] =
          max(spectrum[i] * .80f, min(1.f, float(sqrt(hypot(re, im) * .037))));
    }
    return true;
  }
};
#endif
struct AudioBars {
#ifdef _WIN32
  HANDLE child = nullptr, pipeIn = nullptr;
  unique_ptr<Loopback> native;
#else
  pid_t child = 0;
  int pipeIn = -1;
#endif
  BYTE raw[48]{};
  int used = 0;
  double retry = 0, last = 0;
  wstring state = L"Спектр включится после применения";
  void close() {
#ifdef _WIN32
    if (child) {
      TerminateProcess(child, 0);
      CloseHandle(child);
      child = nullptr;
    }
    if (pipeIn) {
      CloseHandle(pipeIn);
      pipeIn = nullptr;
    }
    native.reset();
#else
    if (child > 0) {
      kill(child, SIGKILL);
      waitpid(child, nullptr, 0);
      child = 0;
    }
    if (pipeIn >= 0) {
      ::close(pipeIn);
      pipeIn = -1;
    }
#endif
    used = 0;
    spectrum.fill(0);
  }
  ~AudioBars() { close(); }
  bool start() {
    auto config = root / "spectrum.conf";
    ofstream f(config);
    f << "[general]\nbars = 48\nframerate = 30\n[input]\n";
#ifndef _WIN32
    f << "method = pulse\nsource = auto\n";
#endif
    f << "[output]\nmethod = raw\nraw_target = /dev/stdout\nbit_format = "
         "8bit\nchannels = mono\n";
    f.close();
#ifdef _WIN32
    P exePath = home / "cava.exe";
    if (!fs::is_regular_file(exePath))
      exePath = L"C:\\Program Files\\cava\\cava.exe";
    if (!fs::is_regular_file(exePath))
      return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE out = nullptr;
    if (!CreatePipe(&pipeIn, &out, &sa, 0))
      return false;
    SetHandleInformation(pipeIn, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out;
    HANDLE null = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                              OPEN_EXISTING, 0, nullptr);
    si.hStdInput = si.hStdError = null;
    PROCESS_INFORMATION pi{};
    wstring command =
        L"\"" + exePath.wstring() + L"\" -p \"" + config.wstring() + L"\"";
    BOOL ok =
        CreateProcessW(exePath.c_str(), command.data(), nullptr, nullptr, TRUE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(out);
    CloseHandle(null);
    if (!ok)
      return false;
    child = pi.hProcess;
    CloseHandle(pi.hThread);
#else
    int p[2];
    if (pipe2(p, O_CLOEXEC))
      return false;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, p[1], 1);
    char *args[] = {(char *)"cava", (char *)"-p", (char *)config.c_str(),
                    nullptr};
    int result = posix_spawnp(&child, "cava", &actions, nullptr, args, environ);
    posix_spawn_file_actions_destroy(&actions);
    ::close(p[1]);
    pipeIn = p[0];
    fcntl(pipeIn, F_SETFL, O_NONBLOCK);
    if (result) {
      child = 0;
      return false;
    }
#endif
    state = L"CAVA  ·  48 полос";
    last = now();
    return true;
  }
  void fallback() {
    close();
#ifdef _WIN32
    native = make_unique<Loopback>();
    if (native->start()) {
      state = L"Спектр Windows  ·  WASAPI";
      return;
    }
    native.reset();
    state = L"Нет звука  ·  проверьте устройство";
#else
    state = L"Установите cava и PulseAudio";
#endif
    retry = now() + 8;
  }
  void tick() {
#ifdef _WIN32
    if (native) {
      if (!native->read())
        fallback();
      return;
    }
#endif
    if (!child) {
      if (now() >= retry && !start())
        fallback();
      return;
    }
    for (int k = 0; k < 32; k++) {
#ifdef _WIN32
      DWORD avail = 0, n = 0;
      if (!PeekNamedPipe(pipeIn, nullptr, 0, nullptr, &avail, nullptr)) {
        fallback();
        return;
      }
      if (!avail)
        break;
      if (!ReadFile(pipeIn, raw + used, min<DWORD>(48 - used, avail), &n,
                    nullptr)) {
        fallback();
        return;
      }
#else
      int n = ::read(pipeIn, raw + used, 48 - used);
      if (n < 0)
        break;
      if (n == 0) {
        fallback();
        return;
      }
#endif
      used += n;
      last = now();
      if (used == 48) {
        for (int i = 0; i < 48; i++)
          spectrum[i] = raw[i] / 255.f;
        used = 0;
      }
    }
    if (now() - last > 1)
      spectrum.fill(0);
  }
} bars;
