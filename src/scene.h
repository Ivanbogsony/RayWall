#pragma once
#include "base.h"
inline int movieFrames(const string& id){
  return id=="ascension"?1004:id=="chess"?1140:id=="prism"?780:0;
}
struct Manifest {
  P dir;
  string id, title, preview;bool custom=false;
};
Manifest manifest(P path) {
  check(plain(path), "Недоступная папка или ссылка");
  auto j = readJ(path / "manifest.json", 32768);
  string id = str(j, "id"), title = str(j, "title"),
         preview = str(j, "preview");
  check(str(j, "format") == "FrostWall" && integer(j, "version", 0, 1, 1) == 1,
        "manifest.json: нужен FrostWall 1");
  check((id=="tinsel" && str(j,"minEngine")=="2.1") || (movieFrames(id) && str(j,"minEngine")=="2.0") || (id=="ascension" && (str(j,"minEngine")=="1.7" || str(j,"minEngine")=="1.8")) || str(j, "minEngine") == "1.0" || (id=="vibe" && str(j,"minEngine")=="1.2") || (id=="planet" && str(j,"minEngine")=="1.5"),
        "Требуемый движок " + str(j, "minEngine") + ", установлен 2.2");
  check(safe(id) && !title.empty() && title.size() < 200 &&
            str(j, "scene") == "scene.json" &&
            (preview.empty() || preview == "preview.png"),
        "manifest.json: проверьте id, title, scene и preview");
  for (auto k : {"author", "license", "description", "quality"})
    check(!str(j, k).empty(), string("manifest.json: ") + k);
  check(j.contains("tags") && j["tags"].is_array(), "manifest.json: tags");
  return {path, id, title, preview};
}
struct Image {
  ComPtr<IWICBitmapDecoder> decoder;
  ComPtr<IWICBitmapFrameDecode> frame;
  ComPtr<IWICFormatConverter> convert;
  UINT w = 0, h = 0;
  Image(P p, UINT maxside, int &bytes) {
    check(plain(p) && fs::is_regular_file(p) && fs::file_size(p) <= 12582912,
          "PNG не найден, ссылка или файл >12 МиБ");
    ComPtr<IWICImagingFactory> factory;
    hr(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                        IID_PPV_ARGS(&factory)),
       "WIC");
    hr(factory->CreateDecoderFromFilename(p.c_str(), nullptr, GENERIC_READ,
                                          WICDecodeMetadataCacheOnDemand,
                                          &decoder),
       "Ошибка PNG");
    GUID type;
    hr(decoder->GetContainerFormat(&type), "PNG");
    check(type == GUID_ContainerFormatPng, "Допустим только PNG");
    hr(decoder->GetFrame(0, &frame), "PNG");
    hr(frame->GetSize(&w, &h), "Размер");
    check(w && h && w <= maxside && h <= maxside,
          "Слишком большое изображение");
    bytes += int(w * h * 4);
    check(bytes <= 33554432, "Более 32 МиБ распакованных изображений");
    hr(factory->CreateFormatConverter(&convert), "WIC");
    hr(convert->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                           WICBitmapDitherTypeNone, nullptr, 0,
                           WICBitmapPaletteTypeCustom),
       "Преобразование PNG");
  }
  void upload(GPU *g, Tex &t,bool backdrop=false) {
    t.w = w;
    t.h = h;
    if(g&&g->cpu){
      bool direct=backdrop&&g->W*g->H<=2500000&&fabs(float(g->W)/g->H-float(w)/h)<.005f;
      t.sw=direct?g->W:!backdrop&&w>=900?int(w+1)/2:w;
      t.sh=direct?g->H:!backdrop&&h>=900?int(h+1)/2:h;
      if(!g->output&&!direct){
        double ratio=min(1.,520./max(w,h));
        t.sw=max(1,int(round(w*ratio)));t.sh=max(1,int(round(h*ratio)));
      }
      ComPtr<IWICBitmapScaler> scaler;
      IWICBitmapSource* source=convert.Get();
      if(t.sw!=int(w)||t.sh!=int(h)){
        ComPtr<IWICImagingFactory> f;
        hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)),"WIC");
        hr(f->CreateBitmapScaler(&scaler),"WIC scale");
        hr(scaler->Initialize(source,t.sw,t.sh,direct?WICBitmapInterpolationModeLinear:WICBitmapInterpolationModeFant),"WIC scale");
        source=scaler.Get();
      }
      t.pixels.resize(size_t(t.sw)*t.sh);
      hr(source->CopyPixels(nullptr,4*t.sw,UINT(t.pixels.size()*4),(BYTE*)t.pixels.data()),"Чтение пикселей");
      return;
    }
    ComPtr<ID3D11Texture2D> texture;
    if (g) {
      D3D11_TEXTURE2D_DESC d = {};
      d.Width = w;
      d.Height = h;
      d.MipLevels = 1;
      d.ArraySize = 1;
      d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
      d.SampleDesc.Count = 1;
      d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      d.Usage=D3D11_USAGE_DEFAULT;
      hr(g->dev->CreateTexture2D(&d, nullptr, &texture), "Текстура");
    }
    // Static images require no persistent CPU write access.
    vector<BYTE> pixels(w * 4 * 64);
    for (UINT y = 0; y < h; y += 64) {
      UINT rows = min(64u, h - y);
      WICRect r = {0, int(y), int(w), int(rows)};
      hr(convert->CopyPixels(&r, 4 * w, UINT(pixels.size()), pixels.data()),
         "Чтение пикселей");
      if(g){
        D3D11_BOX area{0,y,0,w,y+rows,1};
        g->ctx->UpdateSubresource(texture.Get(),0,&area,pixels.data(),4*w,0);
      }
    }
    if (g)
      hr(g->dev->CreateShaderResourceView(texture.Get(), nullptr, &t.view),
         "Текстура");
  }
};
enum Kind {
  GROUP,
  IMAGE,
  RECTANGLE,
  ROUNDRECT,
  ELLIPSE,
  CIRCLE,
  LINE,
  POLYGON,
  LINEAR,
  RADIAL,
  GLOW,
  SNOW,
  STARS,
  SMOKE,
  SPARKS,
  FIRE,
  ROCKER
};
const vector<string> kinds = {"group",  "image", "rect",    "round",  "ellipse",
                              "circle", "line",  "polygon", "linear", "radial",
                              "glow",   "snow",  "stars",   "smoke",  "sparks",
                              "fire",   "rocker"};
const vector<string> controls = {"snow", "wind",     "light", "flicker",
                                 "warm", "activity", "dance", "motion"};
struct Clip {
  float start, len, period = 0;
  vector<float> gaps;
  bool dance;
};
struct Track {
  int key;
  const Clip *clip;
  vector<float> v;
  float sample(double t) const {
    auto &c = *clip;
    if ((c.dance && !cfg.dance) || t < c.start)
      return v.front();
    float age = float(fmod(t - c.start, c.period));
    for (float gap : c.gaps) {
      if (age < gap)
        break;
      age -= gap;
    }
    if (age >= c.len)
      return v.front();
    float u = age / c.len * (v.size() - 1);
    int i = min(int(u), int(v.size()) - 2);
    return lerp(v[i], v[i + 1], .5f - .5f * cosf((u - i) * 3.14159265f));
  }
};
struct Node {
  Kind k;
  float x, y, w, h, alpha, rate, phase, radius, angle, sx, sy, speed, size, amp,
      bright, bounce;
  bool screen, floor;
  string role;
  Pt pivot, shear;
  C color, to, crop, mask, attach;
  bool fixed = false;
  int count = 0;
  Tex *tex = nullptr;
  vector<Node> children;
  vector<Track> tracks;
  vector<C> points, particles;
};
vector<float> nums(const J &a, size_t n, size_t maxn = 0, float l = -8192,
                   float h = 8192) {
  check(a.is_array() && a.size() >= n && a.size() <= (maxn ? maxn : n),
        "Ожидался массив чисел");
  vector<float> out;
  for (auto &v : a)
    out.push_back(number(v, l, h));
  return out;
}
Pt pairJ(const J &j, string k) {
  if (!j.contains(k))
    return {};
  auto a = nums(j.at(k), 2);
  return {a[0], a[1]};
}
int indexOf(const vector<string> &v, string s) {
  auto it = find(v.begin(), v.end(), s);
  check(it != v.end(), "Не поддерживается: " + s);
  return int(it - v.begin());
}
#include "holiday.h"
struct Scene {
  unique_ptr<Holiday> holiday;
  Pt gaze{}, velocity{};
  double gazeClock=0;
  Manifest info;
  GPU *g;
  map<string, Clip> clips;
  map<string, Tex> textures;
  vector<Node> layers;
  map<string, C> palette;
  int bytes = 0, nodes = 0, tracks = 0, verts = 0, parts = 0;
  UINT seed;
  float w, h;
  Pt focus;
  bool contain;
  array<float, 3> density;
  int options = 0;
  C color(string s) {
    if (s.starts_with("$")) {
      check(palette.count(s.substr(1)), "Нет цвета " + s);
      return palette.at(s.substr(1));
    }
    check(s.size() == 7 && s.front() == '#' &&
              s.find_first_not_of("0123456789abcdefABCDEF", 1) == string::npos,
          "Цвет #RRGGBB");
    auto v = stoul(s.substr(1), nullptr, 16);
    return {float(v >> 16) / 255, float((v >> 8) & 255) / 255,
            float(v & 255) / 255, 1};
  }
  float rnd() {
    seed = 1664525u * seed + 1013904223u;
    return float(seed / 4294967296.0);
  }
  Node build(const J &j, int depth, bool parentRock) {
    check(j.is_object() && ++nodes <= 512 && depth <= 8,
          "Слишком много слоёв или групп");
    Node n{};
    n.k = Kind(indexOf(kinds, str(j, "type")));
    n.x = num(j, "x");
    n.y = num(j, "y");
    n.w = num(j, "w", 0, .01f);
    n.h = num(j, "h", n.k == CIRCLE ? n.w : 0, .01f);
    n.sx = num(j, "sx", 1, -8, 8);
    n.sy = num(j, "sy", 1, -8, 8);
    n.angle = num(j, "rotation", 0, -360, 360);
    n.pivot = pairJ(j, "pivot");
    n.shear = pairJ(j, "shear");
    check(abs(n.shear.x) <= 2 && abs(n.shear.y) <= 2, "shear");
    n.alpha = num(j, "opacity", 1, 0, 1);
    n.rate = num(j, "rate", 0, 0, 20);
    n.phase = num(j, "phase");
    n.radius = num(j, "radius", 8, 0, 2048);
    n.speed = num(j, "speed", 25, 0, 500);
    n.size = num(j, "size", 2, .1f, 100);
    n.amp = num(j, "amplitude", .1f, 0, .25f);
    n.bright = num(j, "bright", 0, 0, 4096);
    n.bounce = num(j, "bounce", 0, 0, 100);
    n.screen = j.value("screen", false);
    n.role = str(j, "role");
    n.floor = str(j, "anchor") == "floor";
    n.color = color(str(j, "color", "#ffffff"));
    n.to = color(str(j, "to", "#000000"));
    if (j.contains("attach")) {
      check(parentRock, "attach вне rocker");
      auto a = nums(j["attach"], 3);
      check(abs(a[2]) < 1400, "attach.z");
      n.attach = {a[0], a[1], a[2]};
      n.fixed = true;
    }
    if (n.k != GROUP && n.k != LINE && n.k != POLYGON)
      check(n.w > 0 && n.h > 0, "Нужны w и h");
    if (n.k == IMAGE || n.k == ROCKER) {
      string f = str(j, "file");
      check(f.size() > 11 && f.starts_with("assets/") && f.ends_with(".png") &&
                safe(f.substr(7, f.size() - 11)) && plain(info.dir / "assets"),
            "Недопустимый путь " + f);
      if (!textures.count(f)) {
        check(textures.size() < 20, "Слишком много текстур");
        try {
          Image(info.dir / f, 4096, bytes).upload(g, textures[f],nodes==1&&n.k==IMAGE);
        } catch (exception &e) {
          throw runtime_error(f + ": " + e.what());
        }
      }
      n.tex = &textures.at(f);
      n.crop = {0, 0, float(n.tex->w), float(n.tex->h)};
      if (j.contains("crop")) {
        auto a = nums(j["crop"], 4, 4, 0, 4096);
        check(a[2] && a[3] && a[0] + a[2] <= n.tex->w &&
                  a[1] + a[3] + n.bright <= n.tex->h,
              "crop вне PNG");
        n.crop = {a[0], a[1], a[2], a[3]};
      }
      n.mask = {1, 0, 0, 0};
      for (auto k : {"hole", "disk"})
        if (j.contains(k)) {
          auto v = nums(j[k], 3);
          check(v[2] > 0, "Радиус маски");
          n.mask = {1, (v[0] - n.crop.r) / n.crop.b,
                    (v[1] - n.crop.g) / n.crop.a,
                    (k[0] == 'h' ? 1.f : -1.f) * v[2] / n.crop.b};
        }
    }
    if (n.k == LINE || n.k == POLYGON || n.k == ROCKER || n.k == FIRE) {
      string k = (n.k == LINE || n.k == POLYGON) ? "points" : "profile";
      auto &a = j.at(k);
      check(a.is_array() && a.size() >= (n.k == POLYGON ? 3 : 2) &&
                a.size() <= 256 && (verts += int(a.size())) <= 4096,
            "Неверный размер " + k);
      for (auto &p : a) {
        auto v = nums(p, n.k == ROCKER ? 3 : 2);
        if (k == "profile") {
          check(v[0] >= 0 && (n.points.empty() || v[0] > n.points.back().r),
                "Профиль не возрастает");
          if (n.k == ROCKER)
            check(abs(v[1]) < 1200 && abs(v[2]) < 1000 && v[0] <= 2048,
                  "Глубина профиля");
        }
        n.points.push_back({v[0], v[1], v.size() > 2 ? v[2] : 0});
      }
      if (n.k == LINE)
        n.size = num(j, "width", 1, .1f, 256);
    }
    if (n.k >= SNOW && n.k <= SPARKS) {
      n.count = integer(j, "count", 30, 1, 1500);
      check((parts += n.count) <= 2500, "Лимит частиц");
      for (int i = 0; i < 2 * n.count; i++)
        n.particles.push_back({rnd(), rnd(), rnd(), rnd()});
    }
    if (j.contains("tracks")) {
      check(j["tracks"].is_array(), "tracks");
      for (auto &a : j["tracks"]) {
        auto name = str(a, "clip");
        check(++tracks <= 192 && clips.count(name),
              "Недоступный клип или лимит: " + name);
        int key = indexOf({"x", "y", "rotation", "sx", "sy", "opacity"},
                          str(a, "key"));
        n.tracks.push_back({key, &clips.at(name),
                            nums(a.at("values"), 2, 64,
                                 key == 5   ? 0.f
                                 : key >= 3 ? -8.f
                                            : -8192.f,
                                 key == 5   ? 1.f
                                 : key >= 3 ? 8.f
                                            : 8192.f)});
      }
    }
    if (n.k == GROUP || n.k == ROCKER) {
      check(j.at("layers").is_array(), "layers");
      for (auto &a : j["layers"])
        n.children.push_back(build(a, depth + 1, n.k == ROCKER));
    } else
      check(!j.contains("layers"), "Только группы содержат layers");
    return n;
  }
  Scene(const P &dir, GPU *gpu) : info(manifest(dir)), g(gpu) {
    auto j = readJ(dir / "scene.json");
    w = num(j, "width", 0, 16, 8192);
    h = num(j, "height", 0, 16, 8192);
    check(w && h, "Нет разрешения");
    string fit = str(j, "fit", "cover");
    check(fit == "cover" || fit == "contain", "fit");
    contain = fit == "contain";
    focus = j.contains("focus") ? pairJ(j, "focus") : Pt{.5, .5};
    check(min(focus.x, focus.y) >= 0 && max(focus.x, focus.y) <= 1, "focus");
    seed = integer(j, "seed", 1, 0, 16000000);
    if (j.contains("palette"))
      for (auto &[key, v] : j["palette"].items())
        palette[key] = color(v.get<string>());
    if (j.contains("parameters"))
      for (auto &a : j["parameters"])
        options |= 1 << indexOf(controls, a.get<string>());
    auto q = j.value("profiles", J::object());
    density = {num(q, "eco", .55f, .1f, 1), num(q, "balanced", 1, .1f, 1.5f),
               num(q, "smooth", 1.25f, .1f, 2)};
    if (j.contains("clips"))
      for (auto &[name, a] : j["clips"].items()) {
        auto v = nums(a, 3, 18, 0, 7200);
        check(v[1] >= .01f && clips.size() < 96, "Недопустимый клип");
        Clip c{v[0], v[1]};
        c.dance = name == "dance" || name == "bob";
        for (size_t i = 2; i < v.size(); i++) {
          check(v[i] >= v[1], "Клип длиннее интервала");
          c.period += v[i];
          c.gaps.push_back(v[i]);
        }
        clips[name] = move(c);
      }
    check(j.contains("layers") && j["layers"].is_array() &&
              !j["layers"].empty(),
          "Нет слоёв");
    for (auto &v : j["layers"])
      try {
        layers.push_back(build(v, 1, false));
      } catch (const exception &e) {
        throw runtime_error("scene.json layers[" + to_string(layers.size()) +
                            "]: " + e.what());
      }
    if(info.id=="tinsel"){check(textures.count("assets/parts.png") && textures.count("assets/room.png") && layers.front().tex==&textures.at("assets/room.png") && w==1672 && h==941,"Нет слоёв новогодней сцены");holiday=make_unique<Holiday>();}
    if(info.id=="planet")
      check(textures.count("assets/world.png") && textures.count("assets/faces.png") &&
            textures.count("assets/king.png") && textures.count("assets/sony.png"),"Нет текстур планеты");
    if(info.id=="vibe")
      check(textures.count("assets/faces.png") && textures.count("assets/type.png") && textures.count("assets/sony.png"),"Нет текстур Neural Party");
  }
};
