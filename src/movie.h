#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
bool mediaStarted=false;
struct Movie {
  ComPtr<IMFSourceReader> reader;
  ComPtr<ID3D11Texture2D> texture;
  Tex video{};
  vector<BYTE> pixels;
  int index = -1, w, h, rate, count;
  Movie(GPU &g, const P &dir, bool smooth, int frames)
      : w(1920), h(1080), rate(smooth ? 60 : 30), count(frames) {
    if(!mediaStarted){hr(MFStartup(MF_VERSION),"Media Foundation");mediaStarted=true;}
    auto path = dir / "assets" / (smooth ? "full.mp4" : "eco.mp4");
    check(plain(dir / "assets") && plain(path) && fs::is_regular_file(path) &&
              fs::file_size(path) < 134217728,
          "Файл видео недоступен");
    hr(MFCreateSourceReaderFromURL(path.c_str(), nullptr, &reader),
       "Media Foundation");
    ComPtr<IMFMediaType> type;
    hr(MFCreateMediaType(&type), "MF type");
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
    hr(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr,
                                   type.Get()),
       "H264 NV12");
    ComPtr<IMFMediaType> out;
    hr(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &out),
       "MF output");
    UINT32 a, b;
    hr(MFGetAttributeSize(out.Get(), MF_MT_FRAME_SIZE, &a, &b), "MF size");
    check((a==1920 && (b==1080||b==1088)) ||
          (a==1536 && b==864) || (a==1280 && b==720), "Размер видео");
    w=int(a); h=min(1080,int(b));
    if(g.cpu) pixels.resize(w * h * 3 / 2);
    video.w = w;
    video.h = h;
    if (!g.cpu) {
      D3D11_TEXTURE2D_DESC d{};
      d.Width = w;
      d.Height = h * 3 / 2;
      d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
      d.Format = DXGI_FORMAT_R8_UNORM;
      d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      hr(g.dev->CreateTexture2D(&d, nullptr, &texture), "NV12");
      hr(g.dev->CreateShaderResourceView(texture.Get(), nullptr, &video.view),
         "NV12 view");
    }
  }
  bool seeking=false;
  void resume(double seconds){
    int target=int(fmod(seconds,count/60.)*rate);
    if(target<rate)return;
    PROPVARIANT pos{};pos.vt=VT_I8;
    pos.hVal.QuadPart=LONGLONG(target-1)*10000000/rate;
    seeking=SUCCEEDED(reader->SetCurrentPosition(GUID_NULL,pos));
  }
  void next(int target, GPU &g) {
    ComPtr<IMFSample> sample;
    for (int k = 0; k < 8 && !sample; k++) {
      DWORD flags = 0;
      hr(reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr,
                            &flags, nullptr, &sample),
         "MF frame");
      if (!sample && (flags & MF_SOURCE_READERF_ENDOFSTREAM))
        break;
    }
    check(!!sample, "Видео закончилось раньше времени");
    ++index;
    if(seeking){
      LONGLONG t=0;
      if(SUCCEEDED(sample->GetSampleTime(&t)))index=clamp(int(round(t*1.e-7*rate)),0,target);
      seeking=false;
    }
    if (index!=target)
      return;
    ComPtr<IMFMediaBuffer> buf;
    hr(sample->ConvertToContiguousBuffer(&buf), "MF buffer");
    ComPtr<IMF2DBuffer> plane;
    // Send packed NV12 directly to D3D. Padded output keeps the stride-aware path.
    if(!g.cpu){
      DWORD size=0;
      if(SUCCEEDED(buf->GetCurrentLength(&size)) && size==DWORD(w*h*3/2)){
        BYTE* data=nullptr;
        if(SUCCEEDED(buf->Lock(&data,nullptr,&size))){
          bool packed=size==DWORD(w*h*3/2);
          if(packed)g.ctx->UpdateSubresource(texture.Get(),0,nullptr,data,w,0);
          buf->Unlock();
          if(packed)return;
        }
      }
      pixels.resize(w*h*3/2);
    }
    if (SUCCEEDED(buf.As(&plane))) {
      DWORD len=0;
      hr(plane->GetContiguousLength(&len),"NV12 size");
      if(len==pixels.size()){
        hr(plane->ContiguousCopyTo(pixels.data(),len),"MF planes");
      }else{
        check(w==1920 && len==1920*1088*3/2,"MF stride");
        BYTE* start=nullptr; LONG pitch=0;
        hr(plane->Lock2D(&start,&pitch),"NV12 surface");
        if(pitch>=w){
          for(int y=0;y<h;y++)memcpy(pixels.data()+y*w,start+pitch*y,w);
          for(int y=0;y<h/2;y++)memcpy(pixels.data()+(h+y)*w,start+pitch*(1088+y),w);
        }
        plane->Unlock2D();check(pitch>=w,"NV12 pitch");
      }
    } else {
      BYTE *src = nullptr;
      DWORD len = 0;
      hr(buf->Lock(&src, nullptr, &len), "MF lock");
      if (len == pixels.size()) memcpy(pixels.data(), src, len);
      else if(w==1920 && len==1920*1088*3/2){memcpy(pixels.data(), src, w*h); memcpy(pixels.data()+w*h,src+w*1088,w*h/2);len=DWORD(pixels.size());}
      buf->Unlock();
      check(len == pixels.size(), "NV12 stride");
    }
    if(!g.cpu)g.ctx->UpdateSubresource(texture.Get(),0,nullptr,pixels.data(),w,0);
  }
  void draw(Painter &painter) {
    GPU &g = painter.g;
    int target =
        int(fmod(painter.time, count / 60.) * rate) % (rate == 60 ? count : count/2);
    if (target < index) {
      PROPVARIANT zero{};
      zero.vt = VT_I8;
      hr(reader->SetCurrentPosition(GUID_NULL, zero), "Loop");
      index = -1;
    }

    while (index < target)
      next(target,g);
    float scale = max(float(g.H)/h,float(g.W)/w), width = w*scale, left = (g.W-width)/2, top=(g.H-h*scale)/2;
    if (g.cpu) {
      vector<int> xs(g.W);
      for (int x = 0; x < g.W; x++)
        xs[x] = clamp(int((x - left) / scale), 0, w - 1);
      for (int y = 0; y < g.H; y++) {
        auto row = min(h - 1, int((y-top) / scale));
        auto Y = pixels.data() + row * w,
             uv = pixels.data() + w * h + row / 2 * w;
        for (int x = 0; x < g.W; x++) {
          int u = xs[x], l = 298 * (Y[u] - 16), cb = uv[u & ~1] - 128,
              cr = uv[u | 1] - 128;
          auto c = [](int v) {
            return unsigned(clamp((v + 128) >> 8, 0, 255));
          };
          g.cpu->screen[y * g.W + x] = 0xff000000u | (c(l + 409 * cr) << 16) |
                                       (c(l - 100 * cb - 208 * cr) << 8) |
                                       c(l + 516 * cb);
        }
      }
      g.cpu->present();
      return;
    }

    g.begin();
    painter.quad(T(-1, 1) * Z(2.f / g.W, -2.f / g.H), float(g.W), float(g.H),
                 {1, 1, 1, 1}, {8, float(w), float(h), (g.W/width<1.f ? g.W/width : -g.H/(scale*h))}, &video, 0,
                 {0, 0, float(w), float(h)});
    g.end();
  }
};
