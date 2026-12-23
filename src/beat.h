#pragma once
#include <mmsystem.h>
#include <dsound.h>

// DirectSound repeats the exact number of samples without
// a decoder restart or encoder padding at the seam.
struct BeatPlayer {
  DWORD frames = 412 * 800, bytes = frames * 4;
  double length = frames / 48000.;
  ComPtr<IDirectSound> device;
  ComPtr<IDirectSoundBuffer> buffer;
  bool running = false;
  double retry = 0;
  static bool available(const P& dir, DWORD expected=412*800*4) {
    auto path = dir / "assets" / "beat.pcm";
    error_code ec;
    return plain(dir / "assets") && plain(path) && fs::file_size(path,ec)==expected;
  }
  void stop() {
    if (running && buffer) buffer->Stop();
    running = false;
  }
  void close() {
    stop();
    buffer.Reset();
    device.Reset();
    retry = 0;
  }
  bool load(HWND owner, const P& dir) {
    if (!available(dir,bytes)) return false;
    vector<char> data(bytes);
    if (!ifstream(dir/"assets"/"beat.pcm",ios::binary).read(data.data(),bytes)) return false;
    if (FAILED(DirectSoundCreate(nullptr,device.GetAddressOf(),nullptr)) ||
        FAILED(device->SetCooperativeLevel(owner,DSSCL_NORMAL))) return false;
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,48000,192000,4,16,0};
    DSBUFFERDESC desc{};
    desc.dwSize=sizeof desc;
    desc.dwFlags=DSBCAPS_GLOBALFOCUS|DSBCAPS_GETCURRENTPOSITION2|DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes=bytes;
    desc.lpwfxFormat=&fmt;
    if (FAILED(device->CreateSoundBuffer(&desc,buffer.GetAddressOf(),nullptr))) return false;
    void *p=nullptr;
    DWORD size=0;
    if (FAILED(buffer->Lock(0,bytes,&p,&size,nullptr,nullptr,0))) return false;
    if (size==bytes) memcpy(p,data.data(),bytes);
    return SUCCEEDED(buffer->Unlock(p,size,nullptr,0)) && size==bytes &&
           SUCCEEDED(buffer->SetVolume(-800));
  }
  bool sync(HWND owner,const P& dir,double& animation,int ticks=412) {
    frames=ticks*800; bytes=frames*4;length=frames/48000.;
    if (!buffer && !load(owner,dir)) return false;
    if (!running) {
      auto frame=DWORD(fmod(animation,length)*48000.)%frames;
      if (FAILED(buffer->SetCurrentPosition(frame*4)) ||
          FAILED(buffer->Play(0,0,DSBPLAY_LOOPING))) return false;
      running=true;
    }
    DWORD cursor=0, flags=0;
    if (FAILED(buffer->GetStatus(&flags)) || !(flags&DSBSTATUS_PLAYING) ||
        FAILED(buffer->GetCurrentPosition(&cursor,nullptr))) return false;
    // Keep the visual clock continuous through a wrap of the sound buffer.
    double phase=cursor/192000.;
    animation=phase+max(0.,round((animation-phase)/length))*length;
    return true;
  }
};
