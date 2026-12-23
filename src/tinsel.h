void tinsel(Mat m, float scale, float left, float top, bool copied) {
  if (!copied)
    draw(scene.layers.front(), m, 1, false);
  auto &s = *scene.holiday;
  auto &atlas = scene.textures.at("assets/parts.png");
  auto sprite = [&](Mat p, C r, float alpha = 1.f) {
    if (alpha > .001f)
      quad(m * p, r.b, r.a, {1, 1, 1, alpha}, {1, 0, 0, 0}, &atlas, 0, r);
  };
  auto soft = [&](Mat p, float x, float y, float a, float b, C color,
                  bool screen = true) {
    if (color.a > .002f)
      quad(m * p * T(x - a, y - b), a * 2, b * 2, color, {3}, nullptr, screen);
  };
  auto oval = [&](Mat p, float x, float y, float a, float b, C c) {
    quad(m * p * T(x - a, y - b), a * 2, b * 2, c, {2});
  };
  auto line = [&](Mat p, Pt a, Pt b, float width, C c) {
    float x = b.x - a.x, y = b.y - a.y, r = sqrtf(x * x + y * y);
    if (r > .001f)
      quad(m * p * Mat{x / r, y / r, -y / r, x / r, a.x, a.y} *
               T(0, -width / 2),
           r + .5f, width, c);
  };
  auto smooth = [](float x) {
    x = clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
  };
  POINT cursor{};
  bool valid = g.output && GetCursorPos(&cursor);
  s.tick(time, cursor, valid, cfg.antics);
  if (valid && g.output) {
    RECT r{};
    HWND view = g.cursorWindow(cursor);
    valid = ScreenToClient(view, &cursor) && GetClientRect(view, &r) &&
            r.right > 0 && r.bottom > 0;
    if (valid) {
      cursor.x = MulDiv(cursor.x, g.W, r.right);
      cursor.y = MulDiv(cursor.y, g.H, r.bottom);
    }
  }
  float mx = (cursor.x - left) / scale, my = (cursor.y - top) / scale;
  auto &opt = cfg.holiday;
  float sw = sinf(1.35f * t), cw = cosf(1.35f * t);
  for (int i = 0, n = min(int(s.snow.size()),
                          int(opt[0] * 2.05f * scene.density[cfg.quality]));
       i < n; i++) {
    auto &f = s.snow[i];
    float y = fmodf(f.y + t * f.speed, 422.f) - 16;
    float x = 365 + fmodf(f.x + 680 +
                              (t * f.drift + 12 * (sw * f.cs + cw * f.sn)) *
                                  opt[1] * .01f,
                          680.f);
    float edge = min({x - 376, abs(x - 505) - 25, 390.f - y, 1005.f - x});
    if (x > 847)
      edge = min(edge, 904.f - x + max(0.f, 346 - y) * .34f);
    if (x < 545)
      edge = min(edge, 237 - y);
    if (x < 604)
      edge = min(edge, 337 - y);
    if (x > 853 && y < 81)
      edge = min(edge, 865.f - x + .9f * y);
    if (edge < 4)
      continue;
    float a = clamp((edge - 4) * .08f, 0.f, 1.f) * f.opacity, r = f.size;
    soft({}, x, y, r, r * 1.22f, {.75f, .89f, 1, a});
    if (r > 5.2f)
      soft({}, x, y, r * .54f, r * .60f, {.88f, .95f, 1, a * .72f});
  }
  soft({}, 555, 384, 86, 86,
       {1, .42f, .06f, .19f + .05f * sinf(9 * t) + .035f * sinf(17 * t)});
  const float tau = 6.283185307f;
  bool midnight = s.hour == 0 && s.minute == 0;
  if (midnight && s.second < 40) {
    for (int k = 0; k < 3; k++) {
      float a = fmodf(t * .58f + k * .33f, 1.f),
            r = 99 * (1 - (1 - a) * (1 - a));
      float x = 630 + 105 * k, y = 135 + 86 * (k % 2);
      C tint = k == 0   ? C{1, .36f, .25f}
               : k == 1 ? C{.45f, .85f, 1}
                        : C{1, .76f, .23f};
      tint.a = 1 - a;
      soft({}, x, y, 128, 128, tint);
      for (int j = 0; j < 32; j++) {
        float phi = tau * j / 32, d = j % 2 ? r : r * .65f;
        soft({}, x + d * cosf(phi), y + d * sinf(phi) + 46 * a * a, 5, 6, tint);
      }
    }
  }
  const Pt branches[] = {{824, 607},  {1418, 504}, {924, 333},  {1340, 222},
                         {1488, 665}, {821, 467},  {1456, 385}, {1303, 368}};
  Pt hooks[Holiday::count];
  for (int i = 0; i < Holiday::count; ++i)
    hooks[i] = branches[s.locations[i]];
  // Back to front. The topmost available ornament is always drawn last.
  const Pt pile[] = {{350, 611}, {426, 612}, {283, 627}, {491, 625},
                     {314, 695}, {462, 690}, {389, 705}, {533, 708}};
  const Pt rug{731, 831};
  const Pt treats[] = {{1330, 667}, {673, 607}};
  const Pt candyStart = treats[int(s.hiddenCandy)],
           candyEnd = treats[int(!s.hiddenCandy)];
  const int index = s.index();
  const bool back = s.returning();
  const Pt source = s.dropped ? rug : back ? hooks[index] : pile[index];
  const Pt target = back ? pile[index] : hooks[index];
  float e = float(time - s.started), nap = s.asleep;
  auto ease = [&](float a, float b) { return smooth((e - a) / (b - a)); };
  auto span = [&](float a, float b, float c, float d) {
    return ease(a, b) * (1 - ease(c, d));
  };
  bool fetch = s.action == Holiday::Decorate || s.action == Holiday::Oops,
       drop = s.action == Holiday::Oops;
  bool steal = s.action == Holiday::Steal, fix = s.action == Holiday::Hat,
       tangle = s.action == Holiday::Tangle;
  float tangled = tangle ? span(.2f, 1.3f, 3.8f, 4.9f) : 0;
  float adjust = fix ? span(.3f, 1.9f, 3.4f, 4.8f) : 0;
  float wake = float(time - s.woke),
        startle = wake < 1.2f
                      ? sinf(min(1.f, wake / .36f) * 3.14159f) * expf(-wake)
                      : 0;
  Pt homePos{1115, 675}, p = homePos;
  float size = 1, flap = 0, lean = 0, focus = 0, lookX = 0, lookY = 0;
  auto leg = [&](float from, float to, Pt a, Pt b, float sa, float sb,
                 float height) {
    float f = ease(from, to), arc = 4 * f * (1 - f);
    p = {lerp(a.x, b.x, f), lerp(a.y, b.y, f) - height * arc};
    size = lerp(sa, sb, f);
    flap = max(flap, arc);
    lean = arc * (b.x > a.x ? .14f : -.14f);
  };
  float grab = 0, place = 0;
  Pt pick = steal ? candyStart : source, put = steal ? candyEnd : target;
  const Pt spill{668, 377};
  if (fetch || steal) {
    float d = steal ? 5.f : 8.f, u = e / d;
    auto perch = [](Pt a) { return Pt{a.x - 13, a.y + 77}; };
    Pt from = perch(pick), to = perch(drop ? spill : put);
    if (u < .36f)
      leg(.035f * d, .275f * d, homePos, from, 1, .44f,
          min(121.f, max(0.f, pick.y - 330) * .36f));
    else if (u < .75f)
      leg(.36f * d, .692f * d, from, to, .44f, .44f,
          min(156.f,
              max(0.f, min(pick.y, drop ? spill.y : put.y) - 251) * .48f));
    else
      leg(.75f * d, .995f * d, to, homePos, .44f, 1,
          min(85.f, max(0.f, to.y - 385) * .3f));
    grab = span(.236f * d, .306f * d, .33f * d, .406f * d);
    place = span(.638f * d, .709f * d, .731f * d, .805f * d);
    focus = span(.015f * d, .105f * d, .935f * d, d);
    lookX =
        (pick.x > homePos.x ? .62f : -.62f) * (1 - ease(.14f * d, .24f * d)) +
        (to.x > from.x ? .53f : -.53f) *
            span(.36f * d, .47f * d, .56f * d, .67f * d);
    lookY = .60f * grab + .42f * place;
    if (drop) {
      lookY += .72f * span(5.62f, 5.91f, 6.54f, 7.04f);
      lookX -= .56f * span(5.64f, 6.f, 6.56f, 7.04f);
    }
    flap = max(flap, span(.11f * d, .21f * d, .82f * d, .95f * d) * .52f);
  }
  float flutter = sinf(t * 23);
  p.y += flap * 4 * flutter - 16 * startle;
  p.x += tangled * 17 * sinf(12 * e);
  // Allow clearance above the cap even on the way to the highest branch.
  p.y = max(p.y, 639.f * size + 19);
  float squash = 1 + .009f * sinf(t * 2.7f) - .095f * nap - .07f * grab;
  Mat body = T(p.x, p.y) * Z(size, size) *
             R(lean + .098f + tangled * .10f * sinf(9 * e)) * Z(1, squash);
  double stamp = now();
  float dt = float(clamp(stamp - scene.gazeClock, 0., .1));
  scene.gazeClock = stamp;
  auto follow = [&](float &x, float &v, float goal) {
    float err = x - goal, k = 14, decay = expf(-k * dt), u = (v + k * err) * dt;
    x = goal + (err + u) * decay;
    v = (v - k * u) * decay;
  };
  float gx = valid && cfg.candyLook ? tanhf((mx - 1075) / 395) : 0,
        gy = valid && cfg.candyLook ? tanhf((my - 242) / 305) : 0;
  follow(scene.gaze.x, scene.velocity.x, lerp(gx, lookX, focus) * (1 - nap));
  follow(scene.gaze.y, scene.velocity.y,
         lerp(lerp(gy, lookY, focus), .86f, nap));
  gx = scene.gaze.x;
  gy = scene.gaze.y;
  float tilt = clamp((-.19f + gx * .30f + .038f * sinf(1.74f * t)) *
                             (1 - focus) * (1 - nap) +
                         tangled * .15f * sinf(e * 8) - nap * .39f,
                     -.5f, .32f);
  float yaw = gx * .39f, pitch = gy * .275f;
  Mat neck =
      body * T(9 * gx, -304 + nap * 36 + gy * 5) * R(tilt - .098f) * T(0, -73);
  const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch),
              sp = sinf(pitch);
  auto skull = [&](float u, float v) {
    float x = (u - 771) * .754f, y = (v - 236) * .754f;
    float depth = 125 / (1 + (x * x + y * y) * .000053f) +
                  22 * expf(-.00027f * (x * x + (y - 29) * (y - 29)));
    float X = x * cy + depth * sy, Zz = depth * cy - x * sy;
    return neck.p(X, y * cp + Zz * sp);
  };
  Pt mouth = skull(776, 346);
  float phase = e / (steal ? 5.f : 8.f);
  bool carrying = (fetch || steal) && phase >= .316f && phase < .72f;
  bool lifted = fetch && phase >= .316f;
  // Constrain the beak to the object at both ends of a flight.
  float lock = grab + place;
  if (drop)
    lock = grab + place * (1 - ease(5.76f, 6.01f));
  if (lock > 0) {
    Pt q = grab > 0 ? pick : drop ? spill : put;
    Mat shift = T((q.x - mouth.x) * lock, (q.y - mouth.y) * lock);
    body = shift * body;
    neck = shift * neck;
    mouth = shift.p(mouth.x, mouth.y);
  }
  auto ball = [&](Pt at, float factor, float angle, float alpha = 1.f) {
    Mat pose = T(at.x, at.y) * R(angle) * Z(factor, factor);
    sprite(pose * T(-180, -14), {1104, 522, 360, 464}, alpha);
  };
  auto swing = [&](int i) {
    return .055f * sinf(1.75f * t + s.locations[i] * 3);
  };
  auto candy = [&](Pt at, float angle, float alpha = 1.f) {
    sprite(T(at.x, at.y) * R(angle) * Z(.266f, .266f) * T(-96, -98),
           {522, 664, 491, 188}, alpha);
  };
  for (int i = 0; i < Holiday::count; i++) {
    if (i == index)
      continue;
    if (i < s.filled)
      ball(hooks[i], .165f, swing(i));
  }
  for (int i = Holiday::count - 1; i > s.filled; i--)
    ball(pile[i], .165f, .16f * sinf(i * 5));
  // Stationary objects stay on the scenery layer. Only the object within
  // reach of the beak passes in front of the chest, never over the face.
  auto stationary = [&](bool front) {
    if (!fetch || !lifted || (!drop && !carrying)) {
      bool done = fetch && lifted;
      Pt pos = done ? put : source;
      float angle = done ? (back ? .16f * sinf(index * 5) : swing(index))
                         : (s.dropped ? .63f
                            : back    ? swing(index)
                                      : .16f * sinf(index * 5));
      float a =
          front ? (fetch ? smooth(((done ? place : grab) - .34f) / .66f) : 0)
                : 1;
      if (a > 0)
        ball(pos, .165f, angle, a);
    }
    if (!steal || !carrying) {
      bool done = steal && phase >= .72f;
      float a =
          front ? (steal ? smooth(((done ? place : grab) - .34f) / .66f) : 0)
                : 1;
      if (a > 0)
        candy(done ? candyEnd : candyStart,
              (s.hiddenCandy != done) ? .08f : .15f, a);
    }
  };
  stationary(false);
  if (midnight) {
    Pt star{1240, 94};
    soft({}, star.x, star.y, 170, 170, {1, .67f, .14f, .95f});
    for (int j = 0; j < 5; j++) {
      float a = j * tau / 5 - 1.57f;
      Pt q{star.x + 63 * cosf(a), star.y + 63 * sinf(a)};
      line({},
           Pt{star.x + 63 * cosf(a + 2 * tau / 5),
              star.y + 63 * sinf(a + 2 * tau / 5)},
           q, 12, {1, .8f, .17f});
      soft({}, q.x, q.y, 29, 29, {1, .84f, .22f});
    }
    soft({}, star.x, star.y, 68, 68, {1, 1, .8f});
  }

  soft({}, 1110, 670, 232, 34,
       {.08f, .025f, .012f, .63f * clamp((size - .64f) * 3, 0.f, 1.f)}, false);
  auto wing = [&](int side, float lift) {
    float reach = side > 0 ? adjust : 0;
    float clearance = (side < 0 ? body.x : 1672 - body.x) / size;
    float fold = 1 - smooth((clearance - 325) / 218);
    lift *= 1 - .76f * fold;
    Mat w = body * T(159.f * side, -276) * Z(float(side), 1) *
            R(.95f - lift * 2.07f - 3.04f * reach) *
            Z((.59f + .24f * lift + .14f * reach) * (1 - .19f * fold),
              .36f + .25f * lift);
    sprite(w * T(-64, -94), {9, 592, 492, 359});
  };
  float beat = flap * (.54f + .34f * flutter) + .29f * startle;
  wing(-1, clamp(beat + tangled * (.42f + .24f * sinf(e * 12)), 0.f, 1.f));
  sprite(body * T(-257, -464), {8, 8, 493, 494});
  wing(1, clamp(beat + tangled * (.41f + .24f * cosf(e * 12)), 0.f, 1.f));
  // Garland follows the torso, pulled high over one wing when he gets tangled.
  auto cord = [&](float a) {
    return Pt{-229 + 463 * a, -220.f + 68.f * sinf(4.44f * a) -
                                  tangled * (46 + 56 * sinf(a * 8 + e * 5)) +
                                  flap * 18 * sinf(a * 5 + t * 16)};
  };
  if (tangled > .025f) {
    Pt prev = cord(1);
    for (int j = 1; j <= 32; j++) {
      float a = j * tau / 32;
      Pt q{cord(1).x + tangled * (78 * sinf(a) + 52 * (1 - cosf(a))),
           cord(1).y + tangled * (32 * sinf(a) - 59 * (1 - cosf(a)))};
      line(body, prev, q, 6, {.036f, .055f, .038f});
      if (j % 8 == 4)
        soft(body, q.x, q.y, 23, 23, {1, .46f, .1f, tangled});
      prev = q;
    }
  }
  Pt prev = cord(0);
  for (int j = 1; j <= 26; j++) {
    Pt q = cord(j / 26.f);
    line(body, prev, q, 7, {.036f, .055f, .038f});
    line(body, prev, q, 1.5f, {.4f, .36f, .25f});
    prev = q;
  }
  constexpr C colors[] = {{1, .06f, .025f},
                          {.13f, 1, .08f},
                          {1, .60f, .025f},
                          {.04f, .32f, 1},
                          {1, .07f, .018f}};
  Mat bulbs[5];
  float lights[5];
  for (int i = 0; i < 5; i++) {
    auto q = cord(.02f + i * .24f);
    float r = .57f * cosf(.88f * i) + flap * .38f * sinf(t * 22 + i) +
              tangled * .46f * sinf(t * 8);
    auto b = bulbs[i] = body * T(q.x, q.y) * R(r);
    auto c = colors[i];
    float v = .5f + .5f * cosf(t * (3.28f + .022f * max(0, opt[3] - 100)) +
                               i * 2.52f + .38f * sinf(t * 1.17f));
    float l = lights[i] =
        opt[2] * .01f *
        lerp(.72f, v * v * (3 - 2 * v), min(1.f, opt[3] * .01f)) *
        (1 - .5f * nap);
    quad(m * b * T(-10, 0), 20, 22, {.05f, .09f, .068f, 1});
    quad(m * b * T(-10, 14), 20, 4, {.59f, .42f, .19f, 1});
    float dim = .13f + .76f * min(1.f, l);
    oval(b, 0, 43, 16, 25, {c.r * dim, c.g * dim, c.b * dim});
    oval(b, -5, 35, 3, 7, {1, 1, 1, .54f});
  }
  for (int i = 0; i < 5; i++) {
    auto c = colors[i];
    float l = lights[i];
    c.a = min(.92f, l);
    soft(bulbs[i], 0, 45, 103, 103, c);
    soft(bulbs[i], 0, 45, 27, 42, c);
    soft(bulbs[i], 0, 43, 14, 23, {1, .98f, .8f, min(1.f, 1.31f * l)});
  }
  soft(body, 0, -300, 199, 92, {.045f, .021f, .02f, .75f}, false);
  // Bend a tessellated feather surface around the eye line. Close eyelids by
  // squeezing only the eye patches, retaining the feather texels around them.
  float cycle = fmodf(t, 4.6f);
  float lid = max(nap, 1 - smooth(abs(cycle - 3.52f) / .115f));
  if (fix)
    lid = max(lid, span(1.61f, 1.85f, 2.1f, 2.44f));
  constexpr float u0 = 532, v0 = 26, du = 19.75f, dv = 13.f;
  constexpr int cols = 24, rows = 37;
  array<Pt, cols + 1> last{}, next{};
  for (int j = 0; j <= rows; j++) {
    for (int i = 0; i <= cols; i++) {
      float u = u0 + du * i, v = v0 + dv * j;
      float eye = 1 - smooth((abs(abs(u - 771) - 108) - 23) / 31);
      float dy = v - 217;
      v -= dy * .94f * lid * eye * (1 - smooth((abs(dy) - 36) / 36));
      Pt q = skull(u, v);
      next[i] = m.p(q.x, q.y);
    }
    if (j)
      for (int i = 0; i < cols; i++) {
        Pt v[] = {last[i], last[i + 1], next[i], next[i + 1]};
        box(v, {1, 1, 1, 1}, {1, 0, 0, 0}, &atlas, 0,
            {u0 + i * du, v0 + (j - 1) * dv, du, dv});
      }
    last = next;
  }
  float slip = fix ? span(.1f, 1.32f, 1.94f, 2.42f) : 0;
  Mat hat =
      neck * T(11 + gx * 12, -161 + sp * 58 + slip * 10 + nap * 3) *
      R(-.012f + .024f * sinf(2 * t) + slip * .052f + flap * .025f * flutter) *
      Z(.87f, .715f);
  sprite(hat * T(-309, -180), {1030, 64, 498, 368});
  stationary(true);
  if (steal && carrying) {
    float angle = lerp(s.hiddenCandy ? .08f : .15f, s.hiddenCandy ? .15f : .08f,
                       ease(1.7f, 3.55f));
    float pendulum = span(1.62f, 2.1f, 3.08f, 3.56f);
    if (carrying)
      candy(mouth, angle + pendulum * (1.15f + .48f * sinf(e * 7)));
  }
  if (lifted) {
    float boxAngle = .16f * sinf(index * 5);
    float start = s.dropped ? .63f : back ? swing(index) : boxAngle;
    float finish = drop ? 0 : back ? boxAngle : swing(index);
    if (carrying) {
      float a = lerp(start, finish, ease(2.57f, 5.63f));
      ball(mouth, .165f,
           a + .32f * sinf(e * 6.2f) * span(2.6f, 3.35f, 5.f, 5.72f));
    } else if (drop) {
      float a = max(0.f, e - 5.76f);
      const float accel = 1790;
      float impact = sqrtf((rug.y - spill.y) * 2 / accel);
      float y = min(rug.y, spill.y + .5f * accel * a * a);
      float u = a - impact, v = accel * impact * .31f;
      for (int j = 0; j < 4 && u > 0; j++) {
        float len = 2 * v / accel;
        if (u <= len) {
          y = rug.y - v * u + .5f * accel * u * u;
          break;
        }
        u -= len;
        v *= .36f;
      }
      float f = 1 - powf(1 - min(a / 1.76f, 1.f), 2.f);
      ball({lerp(spill.x, rug.x, f), y}, .165f, .63f * ease(6.41f, 7.44f));
    }
  }
}
