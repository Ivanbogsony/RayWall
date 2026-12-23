// Inside Painter. World coordinates are in 1920x1080 design units.
struct Tile {
  int id;
  float x, y, size, yaw, pitch, roll, flash, alpha;
  C tint;
  Pt project(float u, float v, float z) const {
    float X = u * cosf(yaw) + z * sinf(yaw), Z = z * cosf(yaw) - u * sinf(yaw);
    float Y = v * cosf(pitch) - Z * sinf(pitch);
    float k = size / (1 - .19f * (v * sinf(pitch) + Z * cosf(pitch)));
    return {x + k * (X * cosf(roll) - Y * sinf(roll)),
            y + k * (Y * cosf(roll) + X * sinf(roll))};
  }
};
void party() {
  bool planet=scene.info.id=="planet";
  const float pi = 3.14159265f, tau = 2 * pi;
  float z = min(g.W / 1920.f, g.H / 1080.f);
  Mat m = T(-1, 1) * Z(2.f / g.W, -2.f / g.H) *
          T((g.W - 1920 * z) / 2, (g.H - 1080 * z) / 2) * Z(z, z);
  float glow = planet?.86f:cfg.neon * .01f;
  auto col = [](unsigned n, float a = 1.f) -> C {
    return {((n >> 16) & 255) / 255.f, ((n >> 8) & 255) / 255.f,
            (n & 255) / 255.f, a};
  };
  auto fade = [](C c, float a) {
    c.a = clamp(a, 0.f, 1.f);
    return c;
  };
  auto wash = [](C c, float light, float white, float alpha) -> C {
    return {clamp(c.r * light + white, 0.f, 1.f),
            clamp(c.g * light + white, 0.f, 1.f),
            clamp(c.b * light + white, 0.f, 1.f), clamp(alpha, 0.f, 1.f)};
  };
  auto disk = [&](float x, float y, float a, float b, C c, float r = 0.f) {
    if (c.a > .003f)
      quad(m * T(x, y) * R(r) * T(-a, -b), a * 2, b * 2, c, {2});
  };
  auto shine = [&](float x, float y, float a, float b, C c) {
    if (c.a > .006f)
      quad(m * T(x - a, y - b), a * 2, b * 2, c, {3}, nullptr, 1);
  };
  auto beam = [&](Pt a, Pt b, float s, C c) {
    float dx = b.x - a.x, dy = b.y - a.y;
    quad(m * T(a.x, a.y) * R(atan2f(dy, dx)) * T(0, -s * .5f), hypotf(dx, dy),
         s, c);
  };
  auto text = [&](string str, float cx, float y, float h, int color, float a) {
    Tex *font = &scene.textures.at("assets/type.png");
    float x = cx - str.size() * h * .21f;
    for (unsigned char c : str) {
      int i = c - 32;
      if (i > 0 && i < 96)
        quad(m * T(x - h * .16f, y - h * .5f), .75f * h, h, {1, 1, 1, a},
             {1, 0, 0, 0}, font, 0,
             {float(i % 32 * 24), float((color * 3 + i / 32) * 32), 24, 32});
      x += h * .42f;
    }
  };
  auto fract = [](float f) { return f - floorf(f); };
  auto random = [](UINT i) {
    i = i * 747796405u + 2891336453u;
    i = ((i >> ((i >> 28) + 4)) ^ i) * 277803737u;
    return float((i >> 22) ^ i) / 4294967296.f;
  };
  auto smooth = [](float f) {
    f = clamp(f, 0.f, 1.f);
    return f * f * (3 - 2 * f);
  };
  auto gate = [&](float f, float a, float b, float e) {
    return smooth((f - a) / e) * smooth((b - f) / e);
  };
  float nowStory = fmodf(t, 125), story = cfg.story ? nowStory : 90;
  float F = gate(story, 16, 17.1f, .32f);
  float drift = t * cfg.drift * .01f, rotation = t * cfg.spin * .01f;
  float snow = cfg.flakes * .01f;
  auto flakes = [&](bool foregroundFlake) {
    for (int i = 0; i < int((foregroundFlake ? 55 : 340) * snow *
                            scene.density[cfg.quality]);
         i++) {
      int j = foregroundFlake ? i + 4000 : i;
      float s = .25f + .75f * random(j + 4701), u = random(j),
            v = random(j + 2011);
      float x = 1920 * fract(u + t * (.001f + s * .002f) +
                             .014f * sinf(t * .35f + u * 345));
      float y = 1080 * fract(v + t * (foregroundFlake ? .075f : .027f) * s);
      float r = (foregroundFlake ? 3.5f : 2.f) * s;
      disk(x, y, r, r, col(0xc9e6ff, (foregroundFlake ? .34f : .65f) * s));
      if (foregroundFlake || i % 19 == 0)
        shine(x, y, r * 4, r * 4, col(0x9acdff, .24f * s));
    }
  };
  if(!planet)flakes(false);
  if (!planet && cfg.fireworks)
    for (int j = 0; j < 4; j++) {
      float life = j == 0   ? story - 16
                   : j == 1 ? story - 16.35f
                            : fmodf(t + float(j * 26), 47) - 2;
      if (life < 0 || life > 3.1f)
        continue;
      unsigned epoch = unsigned(t / 47) + j * 123;
      float x = j == 0 ? 422 : j == 1 ? 1480 : 235 + random(epoch) * 1430;
      float y = j < 2 ? 222 : 145 + 160 * random(epoch + 941);
      C base = col(j % 2 ? 0x70deff : 0xffb871);
      float k = 1 - expf(-life * 1.72f);
      for (int i = 0; i < 80; i++) {
        float a = tau * i / 80, r = (80 + random(i) * 116) * k,
              A = (1 - smooth(life / 3.1f)) * (.6f + .4f * sinf(i + life * 20));
        Pt p = {x + r * cosf(a), y + r * sinf(a) + life * life * 25};
        beam(p,
             {p.x - 15 * (1 - k) * cosf(a),
              p.y - 15 * (1 - k) * sinf(a) - life * 3},
             1.6f, fade(base, A));
        shine(p.x, p.y, 7, 7, fade(base, A));
      }
    }
  POINT mouse{};
  bool hover = (planet?cfg.tracking:cfg.interact) && g.output && GetCursorPos(&mouse);
  if (hover && g.output){
    HWND view=g.cursorWindow(mouse);ScreenToClient(view, &mouse);
    RECT r{};
    if(GetClientRect(view,&r) && r.right && r.bottom){
      mouse.x=MulDiv(mouse.x,g.W,r.right);
      mouse.y=MulDiv(mouse.y,g.H,r.bottom);
    }
  }
  float mx = (mouse.x - g.W * .5f) / z + 960,
        my = (mouse.y - g.H * .5f) / z + 540;
  const unsigned colors[] = {0x16ffc3, 0xff8536, 0x897cff, 0xa7c3e3, 0x27bcff,
                             0xa36eff, 0xd4e7ff, 0xff74e1, 0x387aff, 0x16cfff};
  // The inner four follow a shallow arc, with smaller, more distant satellites.
  const float poses[][3] = {
      {960, 502, 299}, {593, 401, 192},  {1322, 405, 188}, {380, 635, 140},
      {695, 700, 160}, {1245, 700, 160}, {1542, 637, 142}, {1204, 176, 120},
      {716, 180, 118}, {960, 151, 168}};
  Tile tiles[10]{};
  int order[10], n = 0;
  int selected = 0;
  for (int i = 0; i < 10; i++)
    if (cfg.models & (1 << i))
      selected++;
  float event = fmodf(t, 41), breakup = gate(event, 10, 14, 1.55f);
  float jump = fmodf(t, 39);
  float land = cfg.festive ? gate(jump, 6.65f, 10.6f, .28f) : 0;
  float hit = cfg.collide ? gate(fmodf(drift, 28), 12, 18, 3) : 0;
  if(planet){
    #include "planet.h"
  }else for (int i = 0; i < 10; i++)
    if (cfg.models & (1 << i)) {
      int slot =
          selected >= 9
              ? n
              : (selected == 1
                     ? 0
                     : (n == 0 && selected % 2 ? 0 : 1 + n - (selected % 2)));
      float p = i * 2.39f, h = drift * (.49f + .23f * random(i + 71)) + p;
      float x = poses[slot][0] + 24 * sinf(.6f * h),
            y = poses[slot][1] + 22 * cosf(h);
      float s = poses[slot][2] * cfg.tileSize * .01f;
      if (selected == 2) {
        x = 730 + n * 460;
        y = 489 + 22 * cosf(h);
        s *= 1.32f;
      }
      if (selected == 3 && slot)
        y += 70;
      if (selected == 1) {
        x = 960 + 16 * sinf(h);
        y = 492 + 24 * cosf(h);
      }
      if (i == 1 || i == 3) {
        x += (i == 1 ? -86 : 86) * hit;
        y += (i == 1 ? 85 : -85) * hit;
      }
      float lit = gate(story, 1 + i * .7f, 4 + i * .7f, .7f) * .35f;
      if (i == 0) {
        s *= 1 + .105f * gate(story, 1, 5, 1.3f);
        y += land * 18;
      }
      if (i == 6)
        lit += gate(story, 13, 16, .6f);
      float dx = mx - x, dy = my - y,
            pull = hover ? 1 - smooth(hypotf(dx, dy) / 350) : 0;
      float yaw = (x - 960) * -.00064f +
                  .37f * sinf(rotation * (.45f + .16f * random(i)) + 1.2f + p) +
                  pull * dx * .0023f;
      float pitch = .21f * cosf(.5f * rotation + p) - .09f - pull * dy * .0023f;
      float roll = .14f * sinf(rotation * .38f + p) + .065f * cosf(p);
      tiles[i] = {i,
                  x + pull * dx * .19f,
                  y + pull * dy * .19f,
                  s * (1 + .055f * pull),
                  yaw,
                  pitch,
                  roll,
                  lit + pull * .5f + F,
                  i == 2 ? 1 - breakup : 1,
                  col(colors[i])};
      order[n++] = i;
    }
  // Resolve intersections in screen space, using the projected radii as masses.
  if (!planet && cfg.collide)
    for (int k = 0; k < 4; k++)
      for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
          auto &a = tiles[order[i]];
          auto &b = tiles[order[j]];
          float dx = a.x - b.x, dy = a.y - b.y, d = max(1.f, hypotf(dx, dy)),
                overlap = (a.size + b.size) * .64f - d;
          if (overlap > 0) {
            float u = overlap / d, f = b.size / (a.size + b.size);
            a.x += dx * u * f;
            a.y += dy * u * f;
            b.x -= dx * u * (1 - f);
            b.y -= dy * u * (1 - f);
            a.roll += .001f * overlap;
            b.roll -= .001f * overlap;
          }
        }
  if (!planet && n > 1) {
    for (int j = 0; j < n; j++) {
      int b = j == 0 ? 1 : (j + 1) % n;
      auto &a = tiles[order[j]], &d = tiles[order[b]];
      float phase = fmodf(t + float(n - j) * 2.5f, n * 2.5f);
      if (phase > 2.4f)
        continue;
      for (int k = 0; k < 17; k++) {
        float u = (phase - .028f * k) / 1.9f;
        if (u < 0 || u > 1)
          continue;
        float x = lerp(a.x, d.x, u), y = lerp(a.y, d.y, u) - 96 * sinf(u * pi);
        shine(x, y, 16, 16, fade(a.tint, glow * (1 - k * .058f)));
        disk(x, y, 2, 2, fade(col(0xffffff), 1 - k * .057f));
      }
    }
  }
  sort(order, order + n,
       [&](int a, int b) { return tiles[a].size < tiles[b].size; });
  for (int j = 0; j < n; j++) {
    Tile &q = tiles[order[j]];
    int i = q.id;
    float x = q.x, y = q.y, S = q.size, A = q.alpha;
    C tint = q.tint;
    float energy = glow * (.54f + q.flash) * A;
    shine(x, y, S * .97f, S * .94f, fade(tint, energy * .6f));
    if(!planet)shine(x, 821 + 22 * sinf(i + t * .31f), S * .96f, S * .078f,
          fade(tint, energy * .19f));
    if (!planet && i == 2 && breakup > 0)
      for (int k = 0; k < 85; k++) {
        float r = breakup * S * (.15f + .8f * random(k)),
              a = k * 2.4f + t * .17f;
        float X = x + cosf(a) * r, Y = y + sinf(a) * r;
        shine(X, Y, 12, 12, fade(tint, breakup));
        disk(X, Y, 2, 2, fade(col(0xdffaff), breakup));
      }
    if (A < .005f)
      continue;
    // Five bevel bands around the rounded square, lit in view space.
    auto contour = [&](int k, float inset, float depth) {
      int side = k / 9;
      float angle = (side + (k % 9) / 8.f) * pi * .5f;
      return q.project(
          (side == 0 || side == 3 ? .295f : -.295f) +
              (.22f - inset) * cosf(angle),
          (side < 2 ? .295f : -.295f) + (.22f - inset) * sinf(angle), depth);
    };
    float depths[] = {-.156f, -.135f, -.10f, .083f, .12f, .136f},
          insets[] = {.045f, .012f, 0, 0, .013f, .04f};
    for (int band = 0; band < 5; band++)
      for (int k = 0; k < 36; k++) {
        Pt a = contour(k, insets[band], depths[band]),
           b = contour((k + 1) % 36, insets[band], depths[band]),
           c = contour(k, insets[band + 1], depths[band + 1]),
           d = contour((k + 1) % 36, insets[band + 1], depths[band + 1]);
        if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) < 0)
          continue;
        float az = atan2f(b.y - a.y, b.x - a.x) - pi * .5f;
        float spec =
            powf(max(0.f, cosf(az + 2.1f + q.yaw * 1.8f + q.pitch)), 10);
        float l = (band == 2 ? .29f : band % 2 ? .94f : .61f) + spec * .46f;
        if (i == 7)
          tint = col(colors[(k / 5 + 1) % 9]);
        C surf =
            wash(tint, l, (band == 2 ? .03f : .18f) + spec * .47f, .94f * A);
        Pt v[] = {m.p(a.x, a.y), m.p(b.x, b.y), m.p(c.x, c.y), m.p(d.x, d.y)};
        box(v, surf, {0}, nullptr, 0, {});
      }
    // Perspective-correct approximation by subdividing the front face.
    auto pos = [&](float u, float v) {
      auto p = q.project((u - .5f) * .982f, (v - .5f) * .982f, .137f);
      return m.p(p.x, p.y);
    };
    if (i == 9) {
      // The supplied pixel art is a separate decal on the bevelled glass body.
      for (int layer = 0; layer < 4; layer++) {
        float inset[] = {.035f, .051f, .071f, .081f};
        for (int k = 0; k < 36; k++) {
          auto a = contour(k, inset[layer], .139f),
               b = contour((k + 1) % 36, inset[layer], .139f);
          float light = .6f + .38f * cosf(.17453f * k + q.yaw + 1.25f);
          C edge[] = {wash(tint, light, .32f, 1),
                      wash(tint, light * .4f, .12f, 1),
                      wash(tint, light * .74f, .25f, 1), col(0x101e39)};
          auto v = g.get(nullptr, 0, 3);
          for (auto pt : {pos(.5f, .5f), m.p(a.x, a.y), m.p(b.x, b.y)})
            *v++ = {pt, {}, {}, edge[layer], {0}};
        }
      }
      Tex *badge = &scene.textures.at("assets/sony.png");
      for (int v = 0; v < 4; v++)
        for (int u = 0; u < 4; u++) {
          float a = u * .25f, b = v * .25f;
          auto point = [&](float s, float r) {
            return pos(.12f + .76f * s, .218f + .564f * r);
          };
          Pt p[] = {point(a, b), point(a + .25f, b), point(a, b + .25f),
                    point(a + .25f, b + .25f)};
          box(p, {1, 1, 1, A}, {1, 0, 0, 0}, badge, 0,
              {a * 77, 3.5f + b * 54, 19.25f, 13.5f});
        }
    } else {
      Tex *atlas = &scene.textures.at("assets/faces.png");
      for (int v = 0; v < 5; v++)
        for (int u = 0; u < 5; u++) {
          float a = u * .2f, b = v * .2f;
          Pt p[] = {pos(a, b), pos(a + .2f, b), pos(a, b + .2f),
                    pos(a + .2f, b + .2f)};
          box(p, {1, 1, 1, A}, {1, 0, 0, 0}, atlas, 0,
              {(i % 3 + a) * 288, (i / 3 + b) * 288, 57.6f, 57.6f});
        }
    }
    for (int k = 0; k < 3; k++) {
      float a = t * (.42f + i * .014f) + i + k * 2.1f;
      float u = cosf(a), v = sinf(a), r = .468f / max(abs(u), abs(v));
      if (min(abs(u), abs(v)) * r > .34f)
        r *= .948f;
      auto p = q.project(r * u, r * v, .141f);
      float b = energy * (.64f + .36f * cosf(3 * a));
      shine(p.x, p.y, S * .18f, S * .18f, fade(q.tint, b));
      shine(p.x, p.y, S * .105f, 3, fade(col(0xffffef), b * 1.8f));
      shine(p.x, p.y, 3, S * .105f, fade(col(0xffffff), b));
    }
    if (q.flash > .01f)
      shine(x, y, S * .85f, S * .85f, fade(q.tint, q.flash * .63f * A));
    if (!planet && cfg.festive) {
      for (int layer = 0; layer < 2; layer++)
        for (int k = 0; k < 23; k++) {
          float f = k / 22.f, u = -.396f + .73f * f;
          auto p = q.project(u, -.47f + .027f * abs(u), .111f);
          float r = S * (.021f + .027f * random(k + i * 101) +
                         .013f * powf(sinf(5 * f + i + t * .12f), 2));
          if (layer == 0)
            disk(p.x, p.y + r * .32f, S * .044f, r, fade(col(0x8dbfea), A),
                 q.roll);
          else
            disk(p.x, p.y, S * .044f, r * .96f, fade(col(0xf6fcff), A), q.roll);
        }
      if (i == 1) {
        float hat = gate(fmodf(t + 6, 25), 0, 20, 1.4f);
        auto p = q.project(-.18f, -.51f, .11f);
        if (hat > 0) {
          float X = p.x, Y = p.y - 70 * (1 - hat);
          for (int layer = 0; layer < 2; layer++)
            for (int k = 0; k < 26; k++) {
              float h = k / 25.f;
              if (!layer)
                disk(X - S * .31f * h * h, Y - S * (.65f * h - .44f * h * h),
                     S * (.24f - .20f * h), .056f * S, col(0xb5102d, hat),
                     -.25f);
              else
                disk(X - S * .31f * h * h,
                     Y - S * (.65f * h - .44f * h * h) - .018f * S,
                     S * (.175f - .15f * h), .036f * S, col(0xf83142, hat),
                     -.25f);
            }
          disk(X, Y, .264f * S, .058f * S, col(0xfffaf0, hat), -.22f);
          disk(X - .33f * S, Y - .20f * S, .08f * S, .08f * S,
               col(0xfffaff, hat));
        }
      }
    }
    if (!planet && i == 4)
      for (int k = 0; k < 6; k++) {
        float f = fract(t * .26f + k * .16f), r = 3 + 9 * f,
              X = x - S * (.52f + .22f * f) + 8 * sinf(k + t), Y = y - S * f;
        float a = gate(f, .02f, 1, .22f) * gate(fmodf(t + 4, 18), 0, 9, 1);
        disk(X, Y, r, r, col(0x47caff, .32f * a));
        disk(X - r * .34f, Y - r * .48f, r * .23f, r * .22f, col(0xe9ffff, a));
      }
  }
  if(planet)return;
  // A small budgie leaves its perch, lands on the centre tile, then looks up.
  if (cfg.festive && (cfg.models & 1)) {
    auto &q = tiles[0];
    float f = gate(jump, 5.55f, 11.63f, 1.1f);
    float turn = gate(story, 20.5f, 26, 1.55f),
          show = max(gate(jump, 3, 14, 1), turn);
    if (show > .001f) {
      auto p = q.project(.07f, -.5f, .07f);
      Pt from = (cfg.models & 32) ? tiles[5].project(-.08f, -.5f, .07f)
                                  : q.project(-.25f, -.5f, .07f);
      float X = lerp(from.x, p.x, f),
            Y = lerp(from.y, p.y, f) - 132 * 4 * f * (1 - f);
      float s = q.size * .00365f;
      auto oval = [&](float x, float y, float a, float b, int c,
                      float ang = 0.f) {
        disk(X + x * s, Y + y * s, a * s, b * s, col(c, show), ang);
      };
      float flap = sinf(28 * t) * f * (1 - f) * 3;
      oval(22, -12, 6, 36, 0x2362ba, -.86f);
      oval(0, -29, 22, 29, 0x178ac0, -.2f);
      oval(-6, -30, 18, 26, 0x42d5ed);
      oval(14 + flap * 13, -27 - flap * 18, 11, 23, 0x194790, -.5f - flap);
      for (int i = 0; i < 4; i++)
        oval(12 + i * 2 + flap * 13, -40 + i * 6 - flap * 18, 8, 2, 0x78dfee,
             -.2f);
      for (int k : {-1, 1})
        oval(k * 9, 0, 6, 3, 0xf3b480);
      float yaw = lerp(-.89f, .08f, turn) + .10f * sinf(3 * t),
            bob = 2 * sinf(t * 3);
      oval(-4, -56 + bob, 23, 23, 0x7ad0f2);
      oval(-4 + 6 * sinf(yaw), -56 + bob, 20, 20, 0xfffcdd);
      for (int k : {1, -1}) {
        float a = yaw + k * .62f;
        if (cosf(a) < .14f)
          continue;
        float u = -4 + 20 * sinf(a), w = 4 * sqrtf(cosf(a));
        oval(u, -51 + bob, 4, 3, 0x564ec6);
        oval(u, -59 + bob, w, fract(t * .28f) < .04f ? .65f : 4.7f, 0x091028);
        if (fract(t * .28f) > .04f)
          oval(u - 1, -61 + bob, 1.4f, 1.4f, 0xffffff);
      }
      oval(-4 + 21 * sinf(yaw), -52 + bob, 5.7f, 6.6f, 0xff9a27);
      oval(-4 + 21 * sinf(yaw), -55 + bob, 6, 3, 0xffdb71);
      oval(14, -62 + bob, 6, 12, 0x262548);
      oval(16, -62 + bob, 3, 8, 0xff5783);
    }
  }
  flakes(true);
  if (cfg.story && story < 26) {
    string title;
    float start = 0;
    int color = 4;
    if (story < 4)
      title = "> Build something amazing";
    else if (story < 8) {
      start = 4;
      title = "const winter = await createMagic()";
      color = 1;
    } else if (story < 12) {
      start = 8;
      title = "Gemini   /   Rendering lights ...";
      color = 2;
    } else if (story < 16) {
      start = 12;
      title = "Cursor   /   Building project ...";
      color = 0;
    } else if (story < 20) {
      start = 16;
      title = "BUILD SUCCESSFUL";
      color = 3;
    } else {
      start = 20;
      title = "> Actually, let's start over...";
      color = 5;
    }
    if (start != 16)
      title = title.substr(0, size_t((story - start) * 19));
    if (fract(t * 1.6f) < .55f)
      title += "_";
    text(title, 960, 891, 32, color, gate(story, 0, 26, .42f));
  }
  if (cfg.countdown) {
    time_t stamp = ::time(nullptr);
    tm local{};
    localtime_s(&local, &stamp);
    int year = local.tm_year + 1901;
    tm end{};
    end.tm_year = year - 1900;
    end.tm_mday = 1;
    end.tm_isdst = -1;
    int rest = max(0, int(difftime(mktime(&end), stamp)));
    char line[80];
    snprintf(line, sizeof line, "%04d   /   %02dD  %02d:%02d:%02d", year,
             rest / 86400, rest / 3600 % 24, rest / 60 % 60, rest % 60);
    text(line, 960, 954, 26, 0, .92f);
  }
}
