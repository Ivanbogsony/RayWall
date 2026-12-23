struct Image {
  GdkPixbuf *pic = nullptr;
  int w, h;
  Image(P p, UINT maxside, int &bytes) {
    check(plain(p) && fs::file_size(p) <= 12582912, "Image");
    auto fmt = gdk_pixbuf_get_file_info(p.c_str(), &w, &h);
    check(fmt && w > 0 && h > 0 && max(w, h) <= int(maxside), "Image bounds");
    bytes += w * h * 4;
    check(bytes <= 33554432, "Atlas limit");
    pic = gdk_pixbuf_new_from_file(p.c_str(), nullptr);
    check(pic, "PNG");
  }
  ~Image() {
    if (pic)
      g_object_unref(pic);
  }
  static void copy(GdkPixbuf *src, int W, int H, void *dest) {
    auto p = gdk_pixbuf_scale_simple(src, W, H, GDK_INTERP_BILINEAR);
    check(p, "Scale");
    auto s = cairo_image_surface_create_for_data(
        (BYTE *)dest, CAIRO_FORMAT_ARGB32, W, H, W * 4);
    auto cr = cairo_create(s);
    gdk_cairo_set_source_pixbuf(cr, p, 0, 0);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(s);
    g_object_unref(p);
  }
  void upload(GPU *g, Tex &t, bool back = false) {
    t.w = w;
    t.h = h;
    if (!g)
      return;
    double ratio = min(1., (g->output ? 960. : 480.) / max(w, h));
    t.sw = max(1, int(round(w * ratio)));
    t.sh = max(1, int(round(h * ratio)));
    if (back && abs(double(w) / h - double(g->W) / g->H) < .005) {
      t.sw = g->W;
      t.sh = g->H;
    }
    t.pixels.resize(t.sw * t.sh);
    copy(pic, t.sw, t.sh, t.pixels.data());
  }
};
