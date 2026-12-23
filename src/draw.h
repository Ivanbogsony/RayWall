#pragma once
#ifndef _WIN32
constexpr int DT_LEFT = 0, DT_CENTER = 1, DT_RIGHT = 2;
void colorDC(HDC d, COLORREF c) {
  cairo_set_source_rgb(d, (c & 255) / 255., ((c >> 8) & 255) / 255.,
                       (c >> 16) / 255.);
}
void fill(HDC d, RECT r, COLORREF c, int round = 0) {
  double a =
      min<double>(px(round), min(r.right - r.left, r.bottom - r.top)) * .5;
  cairo_new_path(d);
  if (a) {
    cairo_arc(d, r.right - a, r.top + a, a, -M_PI_2, 0);
    cairo_arc(d, r.right - a, r.bottom - a, a, 0, M_PI_2);
    cairo_arc(d, r.left + a, r.bottom - a, a, M_PI_2, M_PI);
    cairo_arc(d, r.left + a, r.top + a, a, M_PI, M_PI * 1.5);
  } else
    cairo_rectangle(d, r.left, r.top, r.right - r.left, r.bottom - r.top);
  colorDC(d, c);
  cairo_fill(d);
}
#endif
COLORREF mix(COLORREF a, COLORREF b, double t) {
  t = clamp(t, 0., 1.);
  auto f = [&](int n) {
    return int(((a >> n) & 255) * (1 - t) + ((b >> n) & 255) * t);
  };
  return RGB(f(0), f(8), f(16));
}
void writeText(HDC dc, RECT r, wstring s, COLORREF c, int font, int align,
               bool wrap = false) {
#ifdef _WIN32
  SelectObject(dc, fonts[font]);
  SetTextColor(dc, c);
  DrawText(dc, s.c_str(), -1, &r,
           DT_NOPREFIX | DT_END_ELLIPSIS | align |
               (wrap ? DT_WORDBREAK : DT_SINGLELINE | DT_VCENTER));
#else
  auto l = pango_cairo_create_layout(dc);
  auto f = pango_font_description_from_string(font >= 2 ? "DejaVu Sans Bold"
                                                        : "DejaVu Sans");
  pango_font_description_set_absolute_size(f, px(font == 2   ? 25
                                                 : font == 3 ? 19
                                                 : font == 1 ? 12
                                                             : 14) *
                                                  PANGO_SCALE);
  pango_layout_set_font_description(l, f);
  pango_font_description_free(f);
  pango_layout_set_text(l, utf(s).c_str(), -1);
  pango_layout_set_width(l, (r.right - r.left) * PANGO_SCALE);
  pango_layout_set_height(l, wrap ? (r.bottom - r.top) * PANGO_SCALE : -1);
  pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
  pango_layout_set_alignment(l, (PangoAlignment)align);
  int w, h;
  pango_layout_get_pixel_size(l, &w, &h);
  cairo_move_to(dc, r.left, r.top + (wrap ? 0 : (r.bottom - r.top - h) * .5));
  colorDC(dc, c);
  pango_cairo_show_layout(dc, l);
  g_object_unref(l);
#endif
}
void raster(HDC dc, RECT r, const void *data, int w, int h, int radius = 0) {
  if (!data)
    return;
#ifdef _WIN32
  int saved = SaveDC(dc);
  if (radius) {
    HRGN region = CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1,
                                     px(radius * 2), px(radius * 2));
    ExtSelectClipRgn(dc, region, RGN_AND);
    DeleteObject(region);
  }
  BITMAPINFO b{};
  auto &m = b.bmiHeader;
  m.biSize = sizeof m;
  m.biBitCount = 32;
  m.biPlanes = 1;
  m.biWidth = w;
  m.biHeight = -h;
  SetStretchBltMode(dc, HALFTONE);
  SetBrushOrgEx(dc, 0, 0, nullptr);
  StretchDIBits(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, 0, 0, w,
                h, data, &b, DIB_RGB_COLORS, SRCCOPY);
  RestoreDC(dc, saved);
#else
  cairo_save(dc);
  double a = px(radius);
  if (a) {
    cairo_new_path(dc);
    cairo_arc(dc, r.right - a, r.top + a, a, -M_PI_2, 0);
    cairo_arc(dc, r.right - a, r.bottom - a, a, 0, M_PI_2);
    cairo_arc(dc, r.left + a, r.bottom - a, a, M_PI_2, M_PI);
    cairo_arc(dc, r.left + a, r.top + a, a, M_PI, 1.5 * M_PI);
    cairo_clip(dc);
  }
  cairo_translate(dc, r.left, r.top);
  cairo_scale(dc, double(r.right - r.left) / w, double(r.bottom - r.top) / h);
  auto src = cairo_image_surface_create_for_data(
      (BYTE *)data, CAIRO_FORMAT_RGB24, w, h, w * 4);
  cairo_set_source_surface(dc, src, 0, 0);
  cairo_pattern_set_extend(cairo_get_source(dc), CAIRO_EXTEND_PAD);
  cairo_rectangle(dc, 0, 0, w, h);
  cairo_fill(dc);
  cairo_restore(dc);
  cairo_surface_destroy(src);
#endif
}
void scaleImage(Image &im, int w, int h, void *out) {
#ifdef _WIN32
  ComPtr<IWICImagingFactory> f;
  ComPtr<IWICBitmapScaler> scaler;
  hr(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                      IID_PPV_ARGS(&f)),
     "WIC");
  hr(f->CreateBitmapScaler(&scaler), "WIC");
  hr(scaler->Initialize(im.convert.Get(), w, h, WICBitmapInterpolationModeFant),
     "Scale");
  hr(scaler->CopyPixels(nullptr, 4 * w, 4 * w * h, (BYTE *)out), "Pixels");
#else
  Image::copy(im.pic, w, h, out);
#endif
}
struct Bird {
#ifdef _WIN32
  HBITMAP image = nullptr;
#else
  vector<UINT> image;
#endif
  void clear() {
#ifdef _WIN32
    if (image)
      DeleteObject(image);
    image = nullptr;
#else
    vector<UINT>().swap(image);
#endif
  }
  void load() {
    clear();
    int bytes = 0;
    Image atlas(home / "scenes/winter/assets/plume.png", 1300, bytes);
#ifdef _WIN32
    BITMAPINFO b{};
    auto &m = b.bmiHeader;
    m.biSize = sizeof m;
    m.biBitCount = 32;
    m.biPlanes = 1;
    m.biWidth = 418;
    m.biHeight = -418;
    void *data = nullptr;
    image = CreateDIBSection(nullptr, &b, DIB_RGB_COLORS, &data, nullptr, 0);
    check(image && data, "Parrot");
    scaleImage(atlas, 418, 418, data);
#else
    image.resize(418 * 418);
    scaleImage(atlas, 418, 418, image.data());
#endif
  }
  void draw(HDC dc, int x, int y, double k, double clock, double tilt) {
#ifdef _WIN32
    HDC s = CreateCompatibleDC(dc);
    auto old = SelectObject(s, image);
#else
    auto s = cairo_image_surface_create_for_data(
        (BYTE *)image.data(), CAIRO_FORMAT_ARGB32, 418, 418, 1672);
#endif
    auto part = [&](int sx, int sy, int sw, int sh, double dx, double dy,
                    double w, double h) {
      RECT r = rect(x + int(k * dx), y + int(k * dy), int(k * w), int(k * h));
#ifdef _WIN32
      AlphaBlend(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, s, sx,
                 sy, sw, sh, {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA});
#else
      cairo_save(dc);
      cairo_translate(dc, r.left, r.top);
      cairo_scale(dc, double(r.right - r.left) / sw,
                  double(r.bottom - r.top) / sh);
      cairo_set_source_surface(dc, s, -sx, -sy);
      cairo_rectangle(dc, 0, 0, sw, sh);
      cairo_fill(dc);
      cairo_restore(dc);
#endif
    };
    double bob = sin(clock * 5) * 3;
    part(234, 223, 164, 193, 10, -43, 59 + tilt * 7, 63 + bob);
    part(31, 271, 160, 93, -36, -29, 72, 42);
    part(209, 19, 199, 201, -49 + tilt * 4, -99 + bob, 98, 101);
    part(0, 0, 207, 223, -47 + tilt * 10, -158 + bob * 1.5, 98, 106);
#ifdef _WIN32
    SelectObject(s, old);
    DeleteDC(s);
#else
    cairo_surface_destroy(s);
#endif
  }
} bird;
vector<UINT> sky;
bool skyGame = false;
void backdrop(HDC dc, double t, bool game) {
  if (sky.empty() || game != skyGame) {
    skyGame = game;
    sky.resize(560 * 378);
    for (int j = 0; j < 378; j++)
      for (int i = 0; i < 560; i++) {
        double x = i * 2, y = j * 2;
        double d = 1000;
        auto pane = [&](double X, double Y, double W, double H, double r) {
          double u = abs(x - X - W * .5) - W * .5 + r,
                 v = abs(y - Y - H * .5) - H * .5 + r;
          d = min(d, hypot(max(0., u), max(0., v)) + min(max(u, v), 0.) - r);
        };
        if (!game) {
          pane(22, 78, 1076, 442, 26);
          pane(22, 539, 1076, 192, 26);
        } else
          pane(22, 77, 1076, 650, 30);
        double rim = exp(-abs(d) * .15), ref = d < 0 ? rim * 34 : 0;
        double a = (x + ref * cos(y * .021)) / 1120.,
               b = (y + ref * sin(x * .023)) / 756.;
        double band = b - .14 - .14 * sin(6 * a) - .06 * cos(13 * a),
               glow = exp(-band * band * 19);
        double teal = glow * (.5 + .5 * cos(a * 8)), violet = glow - teal;
        double light = (d < 0 ? 12 : 0) +
                       rim * (21 + 16 * sin(.02 * x + .013 * y)) +
                       max(0., 1 - abs(d) / 1.8) * 83;
        double frost = d < 0 && !game ? .48 : 1;
        auto ch = [&](double c) {
          return unsigned(clamp(c + light, 0., 255.));
        };
        sky[j * 560 + i] =
            (ch(5 + frost * (50 * violet + 12 * teal) + b * 6) << 16) |
            (ch(14 + frost * (105 * teal + 25 * violet) + 8 * b) << 8) |
            ch(32 + frost * (98 * violet + 90 * teal) + b * 16);
      }
  }
  raster(dc, rect(0, 0, width, height), sky.data(), 560, 378);
  for (int i = 0; i < 110; ++i) {
    int x = int(fmod(i * 719.1 + 14 * sin(i + t * .48) + 1120, 1120)),
        y = int(fmod(i * 117.74 + t * (8 + i % 27), 756.));
    int w = 1 + i % 3;
    fill(dc, rect(x, y, w, w),
         mix(RGB(44, 79, 105), text, .32 + .30 * cos(i + t)), 4);
  }
  // Warm and cool fairy lights hanging in arcs.
  for (int i = 0; i < 105; i++) {
    int x = i * 11, y = int(-4 + 14 * abs(sin(x * .014)));
    fill(dc, rect(x, y, 12, 1), RGB(106, 133, 145));
    if (i % 3 == 1) {
      COLORREF light[] = {RGB(255, 195, 103), RGB(103, 241, 222),
                          RGB(255, 115, 147)};
      auto c = light[(i / 3) % 3];
      fill(dc, rect(x, y + 1, 10, 12), mix(bg, c, .35), 10);
      fill(dc, rect(x + 2, y + 2, 6, 8),
           mix(c, text, .38 + .38 * sin(t * 2 + i)), 8);
    }
  }
}
// Refract the current preview through a soft, tinted glass sheet.
// Only a 96 x 106 blur surface is needed, independent of desktop resolution.
void frost(HDC dc, const UINT *frame, int offset) {
  if (!frame)
    return;
  constexpr int W = 96, H = 106;
  array<UINT, W * H> sheet{};
  for (int j = 0; j < H; j++)
    for (int i = 0; i < W; i++) {
      int edge = min({i, j, W - 1 - i, H - 1 - j});
      int x = 251 + int((i + offset * .25) * 2.72) +
              (i < W / 2 ? 1 : -1) * max(0, 8 - edge * 2);
      int y = int(j * 2.7) + (j < H / 2 ? 1 : -1) * max(0, 8 - edge * 2);
      int b = 0, g = 0, r = 0;
      for (int dy = -14; dy <= 14; dy += 7)
        for (int dx = -14; dx <= 14; dx += 7) {
          auto v = frame[clamp(y + dy, 0, 287) * 512 + clamp(x + dx, 0, 511)];
          b += v & 255;
          g += (v >> 8) & 255;
          r += (v >> 16) & 255;
        }
      int shine = clamp(7 - j / 5, 0, 7) + max(0, 13 - edge * 5);
      sheet[j * W + i] = ((12 + r / 145 + shine) << 16) |
                         ((26 + g / 140 + shine) << 8) | (47 + b / 135 + shine);
    }
  raster(dc, rect(700, 88, 386, 422), sheet.data(), W, H, 15);
}
