// Polar night, reflected spectrum and floating glass dock. Shared D3D /
// software path.
void polar() {
  g.begin();
  bool dock = scene.info.id == "launch";
  float z = min(g.W / 1920.f, g.H / 1080.f);
  Mat m =
      T(-1, 1) * Z(2.f / g.W, -2.f / g.H) * T(g.W * .5f, g.H * .5f) * Z(z, z);
  auto shape = [&](float x, float y, float w, float h, C c, float kind = 2,
                   int mode = 0) {
    quad(m * T(x - w / 2, y - h / 2), w, h, c, {kind, w, h, min(w, h) * .47f},
         nullptr, mode);
  };
  C deep{.019f, .044f, .122f, 1}, ice{.026f, .17f, .23f, 1};
  quad(T(-1, 1) * Z(2.f / g.W, -2.f / g.H), float(g.W), float(g.H), deep, {0},
       nullptr, 0, {}, &ice);
  shape(-440, -200, 1470, 910, {.02f, .58f, .52f, .54f}, 3, 1);
  shape(410, 40, 1200, 1030, {.31f, .10f, .80f, .58f}, 3, 1);
  for (int i = 0; i < 175; i++) {
    float a = i * 3.455f, xx = fmodf(i * 713.12f, 2050) - 1025,
          yy = fmodf(i * 271.1f + t * (6 + i % 9), 1130) - 565;
    shape(xx + 8 * sinf(t + a), yy, 2 + i % 4, 2 + i % 4,
          {.74f, .91f, 1, .48f + .28f * sinf(t + a)});
  }
  if (dock) {
    for (int i = 0; i < 9; i++) {
      float x = (i % 3 - 1) * 252, y = (i / 3 - 1) * 238;
      bool linked = !apps[i].empty();
      shape(x, y, 245, 245, {.15f, .76f, .99f, .29f + .12f * sinf(t + i)}, 3,
            1);
      shape(x, y, 188, 188, {.56f, .92f, 1, .36f}, 4);
      shape(x, y, 184, 184, {.025f, .075f, .145f, .92f}, 4);
      quad(m * T(x - 80, y - 80), 160, 160, {1, 1, 1, 1}, {1, 0, 0, 0},
           &scene.textures.at("assets/faces.png"), 0,
           {float(i % 3 * 288), float(i / 3 * 288), 288, 288});
      shape(x, y + 100, linked ? 36 : 12, 7,
            linked ? C{.35f, 1, .7f, 1} : C{.8f, .89f, 1, .5f}, 4);
    }
  } else {
    shape(0, -95, 274, 274, {.4f, .91f, 1, .30f}, 3, 1);
    shape(0, -95, 156, 156, {.92f, 1, 1, .94f});
    shape(27, -118, 151, 151, {.048f, .104f, .22f, 1});
    for (int i = 0; i < 48; i++) {
      float q = i / 47.f, x = (i - 23.5f) * 32;
      float v = g.output
                    ? spectrum[i]
                    : .12f + .5f *
                                 powf(.5f + .5f * sinf(i * .43f + t * 3), 2.f) *
                                 (.7f + .3f * cosf(t * 5 - i));
      float h = 9 + v * 420;
      C col{.16f + .79f * q, .97f - .52f * q, 1, .97f};
      shape(x, 224 - h * .5f, 20, h, col, 4);
      col.a = .21f;
      shape(x, 230 + h * .225f, 19, h * .45f, col, 4);
      shape(x, 222 - h, 55, 55, col, 3, 1);
    }
  }
  g.end();
}
