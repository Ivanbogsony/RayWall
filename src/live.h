#pragma once
// A single silent player. Movies are seekable JPEG streams to avoid a second
// H.264 decoder.
struct MiniPlayer {
  unique_ptr<GPU> device;
  unique_ptr<Scene> content;
  vector<DWORD> offsets;
  ifstream stream;
  vector<BYTE> compressed;
  vector<UINT> rgb;
#ifdef _WIN32
  ComPtr<IWICImagingFactory> factory;
#else
  bool factory = false;
#endif
  int lastIndex = -1;
  double time = 0, due = 0, last = 0;
  bool failed = false;
  void openMovie(const Manifest &item) {
    auto path = home / "gallery" / (item.id + ".fwj");
    check(plain(path) && fs::file_size(path) < 67108864, "Gallery stream");
    stream.open(path, ios::binary);
    DWORD count = 0;
    stream.read((char *)&count, 4);
    check(stream && count > 0 && count <= 1200, "Gallery count");
    offsets.push_back(4 + 4 * count);
    for (DWORD i = 0; i < count; ++i) {
      DWORD size = 0;
      stream.read((char *)&size, 4);
      check(stream && size > 0 && size < 1048576, "Gallery frame");
      offsets.push_back(offsets.back() + size);
    }
    check(offsets.back() == fs::file_size(path), "Gallery size");
#ifdef _WIN32
    hr(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                        IID_PPV_ARGS(&factory)),
       "Gallery WIC");
#else
    factory = true;
#endif
    rgb.resize(512 * 288);
  }
  void decode() {
    int index = int(fmod(time * 20., double(offsets.size() - 1)));
    if (index == lastIndex)
      return;
    compressed.resize(offsets[index + 1] - offsets[index]);
    stream.seekg(offsets[index]);
    check(bool(stream.read((char *)compressed.data(), compressed.size())),
          "JPEG read");
#ifdef _WIN32
    ComPtr<IWICStream> bytes;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapSource> result;
    hr(factory->CreateStream(&bytes), "Stream");
    hr(bytes->InitializeFromMemory(compressed.data(), DWORD(compressed.size())),
       "JPEG data");
    hr(factory->CreateDecoderFromStream(
           bytes.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder),
       "JPEG");
    hr(decoder->GetFrame(0, &frame), "JPEG frame");
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    check(w == 512 && h == 288, "JPEG size");
    hr(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGR, frame.Get(),
                              &result),
       "JPEG RGB");
    hr(result->CopyPixels(nullptr, 2048, UINT(rgb.size() * 4),
                          (BYTE *)rgb.data()),
       "Gallery pixels");
#else
    auto loader = gdk_pixbuf_loader_new_with_type("jpeg", nullptr);
    check(loader, "JPEG");
    bool ok = gdk_pixbuf_loader_write(loader, compressed.data(),
                                      compressed.size(), nullptr);
    ok = gdk_pixbuf_loader_close(loader, nullptr) && ok;
    auto frame = gdk_pixbuf_loader_get_pixbuf(loader);
    if (ok && frame)
      Image::copy(frame, 512, 288, rgb.data());
    g_object_unref(loader);
    check(ok && frame, "JPEG frame");
#endif
    lastIndex = index;
  }
  void tick(double t) {
    if (failed || t < due)
      return;
    auto &m = library[selection];
    try {
      if (!device && !factory) {
        if (movieFrames(m.id))
          openMovie(m);
        else {
          device = make_unique<GPU>(nullptr, 512, 288);
          content = make_unique<Scene>(m.dir, device.get());
        }
        last = now();
      }
      double speed = m.id == "planet"                    ? cfg.orbit[5] * .01
                     : (musical(m.id) || m.id == "tinsel" || m.id == "vibe") ? 1.
                                                         : cfg.motion * .01;
      time += clamp(t - last, 0., .10) * speed;
      last = t;
      if (factory)
        decode();
      else {
        Painter p{*device, *content, time};
        p.frame();
      }
      vector<BYTE>().swap(thumb);
      due = max(t + (factory ? .049 : .040), now() + .003);
    } catch (const exception &e) {
      logText(wide(e.what()));
      *this = MiniPlayer{};
      failed = true;
    }
  }
  const UINT *pixels() const {
    if (failed)
      return nullptr;
    if (device)
      return device->cpu->screen.data();
    return rgb.empty() ? nullptr : rgb.data();
  }
};
MiniPlayer live;
void stopLive() { live = MiniPlayer{}; }
