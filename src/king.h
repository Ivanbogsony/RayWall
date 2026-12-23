// Local coordinates are relative to the centre of the moving perch.
{
  auto *bird = &scene.textures.at("assets/king.png");

  float phase = t * .94f;
  float x = 1253 + 9 * sinf(phase * .66f), y = 653 + 13 * sinf(phase);
  float dx = mx - x + 20, dy = my - y + 202;
  float dt = float(clamp(now() - scene.gazeClock, 0., .1));
  scene.gazeClock = now();
  // Analytic critically damped tracking, independent of render frequency.
  auto follow = [&](float &value, float &speed, float goal) {
    float err = value - goal, k = 16, decay = expf(-k * dt),
          u = (speed + k * err) * dt;
    value = goal + (err + u) * decay;
    speed = (speed - k * u) * decay;
  };
  follow(scene.gaze.x, scene.velocity.x, hover ? tanhf(dx / 320) : 0);
  follow(scene.gaze.y, scene.velocity.y, hover ? tanhf(dy / 285) : 0);
  float gx = scene.gaze.x, gy = scene.gaze.y;
  float lean = .012f * sinf(t * .82f) + .007f * gx;
  float size = 247 + 4 * cosf(phase);
  Tile badge{9,
             x,
             y,
             size,
             .075f * cosf(.83f * t) + gx * .032f,
             -.03f + .034f * sinf(t * .74f) - gy * .026f,
             lean,
             0,
             1,
             {}};
  auto panel = [&](float u, float v, float depth) {
    return badge.project(u - .5f, (v - .5f) * .92f, depth);
  };
  auto point = [&](Pt p) { return m.p(p.x, p.y); };
  // Textured surface tessellated in model space. The face and its enamel
  // inset are separate planes with a small depth offset.
  auto surface = [&](Tex *tex, C crop, int cols, int rows, auto project,
                     float alpha) {
    for (int j = 0; j < rows; j++)
      for (int i = 0; i < cols; i++) {
        float a = float(i) / cols, b = float(j) / rows, c = float(i + 1) / cols,
              d = float(j + 1) / rows;
        Pt v[] = {project(a, b), project(c, b), project(a, d), project(c, d)};
        box(v, {1, 1, 1, alpha}, {1, 0, 0, 0}, tex, 0,
            {crop.r + a * crop.b, crop.g + b * crop.a, crop.b / cols,
             crop.a / rows});
      }
  };
  Pt foot = panel(.46f, .036f, .06f);
  Mat perch = m * T(foot.x, foot.y) * R(lean);
  float breath = 1 + .009f * sinf(t * 3.1f);
  Mat torso = perch * Z(.425f, .425f * breath) * T(-265, -604);
  auto part = [&](Mat matrix, float X, float Y, float W, float H) {
    quad(matrix * T(X, Y), W, H, {1, 1, 1, 1}, {1, 0, 0, 0}, bird, 0,
         {X, Y, W, H});
  };
  // Tail passes behind the plaque. The curled toes overlap its front lip.
  part(torso, 365, 606, 304, 237);
  part(torso, 365, 843, 386, 175);
  part(torso, 669, 788, 15, 55);
  shine(x, y, 187, 172, col(0xff9c18, .22f * light));
  for (float depth : {-.09f, -.043f, .005f, .06f})
    surface(
        bird, {1096, 536, 422, 403}, 5, 5,
        [&](float a, float b) { return point(panel(a, b, depth)); }, 1);
  // Plot the original emblem directly on the enamel. Both ends of every
  // stroke share the front plane of the rim, including its perspective.
  auto ink = [&](float a, float b) {
    return panel(.5f + a / 248, .5f + b / 227, .06f);
  };
  auto stroke = [&](float x1, float y1, float x2, float y2) {
    Pt p = ink(x1, y1), q = ink(x2, y2);
    auto c = col(y1 > 29 ? 0xffdda4 : 0x79efff);
    beam(p, q, 7, fade(c, .17f));
    beam(p, q, 3.8f, c);
    disk(p.x, p.y, 1.9f, 1.9f, c);
    disk(q.x, q.y, 1.9f, 1.9f, c);
  };
  auto arcMark = [&](float cx, float cy, float rx, float ry, float a, float b) {
    for (int k = 0; k < 18; k++) {
      float u = a + (b - a) * k / 18, v = a + (b - a) * (k + 1) / 18;
      stroke(cx + rx * cosf(u), cy + ry * sinf(u), cx + rx * cosf(v),
             cy + ry * sinf(v));
    }
  };
  for (float y0 : {-43.f, 0.f, 43.f})
    stroke(-64, y0 - 16, -64, y0 + 16);
  for (int row = 0; row < 2; row++) {
    float y0 = row * 43 - 38;
    for (float a : {-47.f, -26.f})
      stroke(a, y0, a + 10, y0);
    if (!row)
      stroke(17, y0, 27, y0);
    arcMark(row ? 55 : 48, y0, 9, 10, 0, tau);
  }
  arcMark(-3, -38, 11, 16, -1.34f, 1.34f);
  stroke(12, -11, 0, 5);
  stroke(0, 5, 12, 16);
  stroke(18, 5, 28, 5);
  stroke(-49, 59, -9, 59);
  arcMark(0, 43, 11, 16, -1.36f, 1.36f);
  float pulse = .5f + .5f * cosf(t * 2.7f);
  shine(x, y, 110, 81, col(0x00aaff, light * (.07f + .12f * pulse)));
  for (int i = 0; i < 2; i++) {
    float a = fract(.146f * t + i * .5f);
    Pt p = panel(.14f + .72f * a, i ? .047f : .949f, .064f);
    sparkle(p.x, p.y, light * sinf(pi * a), 34);
  }
  part(torso, 8, 35, 642, 571);
  part(torso, 8, 606, 357, 70);
  // A convex head with an articulated neck and a raised beak.
  float yaw = gx * .48f, pitch = gy * .335f;
  float tilt = -.085f + .29f * gx + .055f * sinf(1.37f * t);
  Mat neck = perch * T(-6, -146 * breath) * R(tilt) * T(0, -54 + gy * 5);
  auto skull = [&](float u, float v) {
    float X = (u - 1026) / 240, Y = (v - 276) / 240;
    float D = X * X + Y * Y;
    float depth = 74 * max(0.f, 1 - D * .83f) +
                  9 * expf(-18 * (X * X + (Y - .14f) * (Y - .14f)));
    float sx = X * 88 * cosf(yaw) + depth * sinf(yaw);
    float sz = depth * cosf(yaw) - X * 88 * sinf(yaw);
    float sy = Y * 87 * cosf(pitch) + sz * sinf(pitch);
    return neck.p(sx, sy);
  };
  surface(
      bird, {765, 21, 510, 509}, 24, 24,
      [&](float u, float v) { return skull(765 + 510 * u, 21 + 509 * v); }, 1);
  for (float eye : {911.f, 1142.f}) {
    if (lid > .01f)
      for (int j = -12; j <= 12; j++) {
        float q = j / 12.f, h = 40 * sqrtf(1 - q * q), gap = (1 - lid) * 40;
        if (h <= gap)
          continue;
        auto strip = [&](float lo, float hi, C c) {
          float a = eye + q * 30;
          Pt pts[] = {skull(a - 1.6f, lo), skull(a + 1.6f, lo),
                      skull(a - 1.6f, hi), skull(a + 1.6f, hi)};
          box(pts, c, {0}, nullptr, 0, {});
        };
        strip(259 - h, 259 - gap, col(eye < 1000 ? 0xc6c0cc : 0x9faaca));
        strip(259 + gap, 259 + h, col(0xa6afc8));
        strip(258 - gap, 262 - gap, col(0x302937));
      }
  }
  // Crown rotates with the head; gold highlights follow its jewels.
  Mat crown = neck * T(11 * sinf(yaw), -70 + gy * 6) *
              Z(.296f * cosf(.55f * yaw), .276f) * T(-872, -788);
  part(crown, 681, 557, 385, 278);
  for (Pt gem : {Pt{872, 591}, Pt{775, 633}, Pt{1029, 664}}) {
    Pt a = crown.p(gem.x, gem.y);
    float b = light * powf(.5f + .5f * sinf(gem.x + t * 2.35f), 4);
    quad(T(a.x, a.y) * Z(2.f / g.W, -2.f / g.H) * T(-16, -16), 32, 32,
         col(0xffdc7b, b), {3}, nullptr, 1);
  }
}
