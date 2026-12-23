// The planet is composed in the coordinate system of its painted sky.
auto &world = scene.textures.at("assets/world.png");
if (g.cpu && world.sw == g.W && world.sh == g.H &&
    abs(float(g.W) / g.H - 16.f / 9) < .003f)
  memcpy(g.cpu->screen.data(), world.pixels.data(), g.cpu->screen.size() * 4);
else
  quad(m, 1920, 1080, {1, 1, 1, 1}, {1, 0, 0, 0}, &world, 0,
       {0, 0, float(world.w), float(world.h)});
const float scale = 1920.f / 1672;
m = m * Z(scale, 1080.f / 941);
mx /= scale;
my *= 941.f / 1080;
float stars = cfg.orbit[2] * .01f, light = cfg.orbit[3] * .01f,
      water = cfg.orbit[4] * .01f;
auto sparkle = [&](float x, float y, float strength, float size) {
  shine(x, y, size, size, col(0xffac37, strength * .76f));
  shine(x, y, size * .93f, 1.8f, col(0xfff9cd, strength));
  shine(x, y, 1.8f, size * .78f, col(0xfff7c7, strength));
};
for (int k = 0; k < int(190 * stars * scene.density[cfg.quality]); k++) {
  float x = random(k + 6) * 1672, y = random(k + 2222) * 941;
  if (hypotf(x - 841, y - 432) < 395 ||
      (x > 1110 && x < 1490 && y > 200 && y < 761) ||
      (x < 420 && y > 220 && y < 461))
    continue;
  float a = .5f + .5f * cosf(t * (.7f + random(k)) + 11 * k);
  shine(x, y, 3 + 6 * a, 3 + 6 * a, col(0xa6caff, a * .68f));
  disk(x, y, .5f + a, .5f + a, col(0xe6faff, a));
}
shine(617, 135, 137, 123, col(0xff9621, .14f + .10f * sinf(t * 1.2f)));
shine(617, 135, 210, 6, col(0xffce75, .25f + .18f * cosf(t * .98f)));
// Paths follow the visible orbital arcs and disappear behind the globe.
auto arc = [&](Pt a, Pt b, Pt c, Pt d, float speed, float offset) {
  for (int i = 0; i < 80; i++) {
    float u = fract(t * speed + offset + random(i + 17)), v = 1 - u;
    auto bez = [&](float A, float B, float C0, float D) {
      return v * v * v * A + 3 * u * v * v * B + 3 * u * u * v * C0 +
             u * u * u * D;
    };
    float x = bez(a.x, b.x, c.x, d.x), y = bez(a.y, b.y, c.y, d.y);
    float power = light * gate(u, 0, 1, .08f);
    if (i < 3)
      sparkle(x, y, power, 18 + 5 * sinf(t * 4 + i));
    else {
      y += 12 * sinf(i + t) * random(i + 4);
      disk(x, y, 1.25f, 1.25f, col(0xffcd6b, power * .8f));
    }
  }
};
if (light > 0) {
  arc({445, 425}, {-174, 727}, {-34, 990}, {1138, 590}, .084f, 0);
  arc({1203, 210}, {1648, 69}, {1817, 241}, {1394, 490}, -.125f, .31f);
  arc({240, 790}, {488, 916}, {989, 916}, {1187, 750}, .102f, .45f);
  for (auto p : {Pt{419, 258},
                 Pt{1040, 137}, Pt{1115, 214}, Pt{1093, 302}})
    sparkle(p.x, p.y, light * powf(.5f + .5f * sinf(p.x + t * 2.35f), 4), 21);
}
// Water accelerates over the cliff, then disperses in mist.
auto cascade = [&](float x, float y, float w, float h, float bend) {
  if (water <= 0)
    return;
  for (int k = 0; k < 36; k++) {
    float u = fract(random(k) + t * (.58f + .4f * random(k + 93))), v = u * u;
    float px = x + w * (random(k + 66) - .5f) + bend * smooth(u),
          py = y + h * v;
    float a = water * .42f * gate(u, 0, 1, .18f);
    beam({px, py}, {px + bend * .045f, py + 1 + u * 7}, .7f + random(k),
         col(0xd6faff, a));
    if (k < 12)
      shine(px + 5 * sinf(t + k), y + h - 12 * u, 9, 7,
            col(0xaedfff, a * .55f));
  }
};
cascade(883, 554, 34, 98, -9);
cascade(1014, 292, 22, 44, -11);
cascade(618, 364, 11, 54, -7);
cascade(956, 476, 15, 28, -8);
for (int k = 0; k < 40; k++) {
  float u = fract(.21f * t + random(k)), x = 553 + 144 * u,
        y = 425 + random(k + 13) * 22 - 6 * sinf(pi * u);
  shine(x, y, 3 + random(k) * 9, 1.5f,
        col(0x86fff9, water * sinf(u * pi) * .55f));
}
// Eyelids track the tilt of each head.
auto blink = [&](float x, float y, float r, float a, float u, int tone) {
  if (u <= 0)
    return;
  for (int i = -12; i <= 12; i++) {
    float h = r * i / 12.f, l = r * sqrtf(max(0.f, 1 - (i * i) / 144.f));
    float gap = (1 - u) * r;
    if (l > gap) {
      Mat eye = m * T(x, y) * R(a);
      for (float side : {-1.f, 1.f})
        quad(eye * T(h - r / 22, side < 0 ? -l : gap), r / 10, l - gap,
             col(tone), {0});
      quad(eye * T(h - r / 22, -gap), r / 10, 1.6f, col(0x201e32), {0});
    }
  }
};
float lid = gate(fmodf(t + 1, 6.7f), 3, 3.27f, .11f);
#include "king.h"
blink(296, 278, 6.7f, .28f, gate(fmodf(t, 4.92f), 2, 2.25f, .10f), 0xeecf34);
if (cfg.pilot) {
  float u = fract((t + 4.3f) / 26), x = -95 + 1880 * u,
        y = 200 - 147 * sinf(u * pi) - 26 * sinf(u * tau);
  float a = atan2f(-147 * pi * cosf(u * pi) - 26 * tau * cosf(u * tau), 1880);
  float s = 1 - .55f * u;
  if (x < 516 || x > 1150) {
    auto local = [&](float l, float b) {
      return Pt{x + s * (l * cosf(a) - b * sinf(a)),
                y + s * (b * cosf(a) + l * sinf(a))};
    };
    float opacity = 1 - gate(x, 390, 1275, 120);
    auto tail = local(-18, 0);
    beam(local(-109, 0), tail, 1.3f, col(0xff9a42, opacity * .76f));
    for (int j = 0; j < 15; j++) {
      auto p = local(-21 - j * 4, 0);
      shine(p.x, p.y, 17 - j, 8 - j * .45f,
            col(0xff8a29, opacity * (1 - j / 15.f)));
    }
    auto hull = [&](float l, float b, float w, float h, int color) {
      auto p = local(l, b);
      disk(p.x, p.y, s * w, s * h, col(color, opacity), a);
    };
    hull(0, 0, 28, 8, 0xffbb5b);
    hull(1, 0, 25, 6, 0x443353);
    hull(2, -2, 19, 4, 0x9fe5fa);
    hull(4, -4, 14, 1.8f, 0xfffdda);
    hull(-22, 0, 4, 3, 0xffffc5);
  }
}
// Independent, perspective-projected enamel satellites.
const float anchors[9][4] = {
    {414, 754, 196, .19f},  {339, 508, 100, .18f},   {1441, 361, 114, .14f},
    {648, 790, 119, .08f},  {232, 616, 126, .19f},   {855, 775, 118, .2f},
    {1034, 701, 98, -.28f}, {1539, 231, 108, -.14f}, {1419, 119, 81, -.15f}};
float driftTime = cfg.orbit[1] * .01f * t;
if (cfg.orbit[0] > 0)
  for (int i = 0; i < 9; i++) {
    auto p = anchors[i];
    float h = driftTime * (.46f + .19f * random(i)) + i * 2.21f;
    float x = p[0] + 16 * sinf(h), y = p[1] + 11 * cosf(h * .95f);
    float dx = mx - x, dy = my - y,
          pull = hover ? 1 - smooth(hypotf(dx, dy) / 215) : 0;
    float size = p[2] *
                 (cfg.orbit[0] <= 100 ? cfg.orbit[0] * .01f
                                      : 1 + (cfg.orbit[0] - 100) * .0013f) *
                 (1 + .04f * cosf(h) + .05f * pull);
    tiles[i] = {i,
                x + pull * dx * .12f,
                y + pull * dy * .12f,
                size,
                .31f * sinf(h + .27f) + pull * dx * .003f,
                -.19f + .18f * cosf(h) + pull * dy * .002f,
                p[3] + .095f * sinf(.72f * h),
                .37f * pull,
                1,
                col(colors[i])};
    order[n++] = i;
  }

