#pragma once
struct CatchGame {
  struct Drop {
    float x, y, v;
    int type;
  };
  vector<Drop> drops;
  struct Spark {
    float x, y, vx, vy, life;
    COLORREF color;
  };
  vector<Spark> sparks;
  float player = 560, goal = 560, speed = 0, clock = 0, spawn = .15f,
        shield = 0, hit = 0;
  int score = 0, record = 0, lives = 3, chain = 0, mode = 0;
  bool left = false, right = false;
  double stamp = 0;
  unsigned seed = 0;
  int random(int n) {
    seed = 1664525u * seed + 1013904223u;
    return (seed >> 8) % n;
  }
  void reset() {
    *this = CatchGame{};
    ifstream(root / "winter.best") >> record;
    stamp = now();
    seed = unsigned(fmod(stamp * 1000, 4294967295.));
  }
  void toggle() {
    if (mode == 3)
      reset();
    mode = mode == 1 ? 2 : 1;
    stamp = now();
    left = right = false;
  }
  void step(float dt) {
    clock += dt;
    spawn -= dt;
    shield -= dt;
    hit -= dt;
    if (left || right)
      goal = clamp(goal + (int(right) - int(left)) * dt * 820, 91.f, 1029.f);
    speed = clamp((goal - player) * 15.f, -1210.f, 1210.f);
    player += speed * dt;
    if (spawn <= 0) {
      int r = random(100);
      int type = r < 21 ? 1 : r < 30 ? 2 : 0;
      float x = 82 + random(956);
      if (!drops.empty() && abs(drops.back().x - x) < 120)
        x = x < 560 ? x + 210 : x - 210;
      drops.push_back(
          {x, 102.f, 182 + min(clock * 4, 235.f) + random(60), type});
      spawn = max(.31f, .70f - clock * .007f);
    }
    for (auto &d : drops) {
      d.y += d.v * dt;
      if (d.y > 520 && d.y < 627 && abs(d.x - player) < 58) {
        if (d.type == 1) {
          if (shield <= 0 && hit <= 0) {
            lives--;
            hit = 1.1f;
            chain = 0;
          }
        } else {
          if (d.type == 2)
            shield = 5;
          score += (d.type == 2 ? 30 : 10) * min(5, 1 + chain / 5);
          chain++;
          if (score > record) {
            record = score;
            ofstream(root / "winter.best") << record;
          }
        }
        for (int k = 0; k < 14; k++)
          sparks.push_back({d.x, d.y, float(random(330) - 165),
                            float(-random(290)), .56f,
                            d.type == 1 ? blue : RGB(255, 215, 112)});
        d.y = 900;
        if (lives <= 0) {
          mode = 3;
          break;
        }
      } else if (d.y >= 707 && d.type == 0)
        chain = 0;
    }
    erase_if(drops, [](auto &d) { return d.y >= 707; });
    for (auto &p : sparks) {
      p.x += dt * p.vx;
      p.y += dt * p.vy;
      p.vy += dt * 590;
      p.life -= dt;
    }
    erase_if(sparks, [](auto &p) { return p.life <= 0; });
  }
  void tick(double t) {
    float dt = float(clamp(t - stamp, 0., .08));
    stamp = t;
    while (dt > 0 && mode == 1) {
      float sub = min(.008f, dt);
      step(sub);
      dt -= sub;
    }
  }
  void draw(HDC dc, auto label, auto btn) {
    constexpr COLORREF gold = RGB(255, 215, 118), red = RGB(248, 79, 107);
    label(L"Подарки для Лучика", 32, 19, 311, 48, text, 2);
    label(to_wstring(score) + L"   ×" + to_wstring(min(5, 1 + chain / 5)), 350,
          21, 139, 44, gold, 3, DT_CENTER);
    label(L"Рекорд  " + to_wstring(record), 500, 20, 155, 46, text, 0,
          DT_CENTER);
    label(wstring(lives, L'♥'), 667, 17, 115, 48, red, 2, DT_CENTER);
    if (mode == 1)
      btn(81, 788, 24, 139, 36, L"Пауза");
    btn(80, 938, 24, 151, 36, L"В галерею");
    for (int i = 0; i < 33; i++) {
      int x = 65 + 30 * i, h = 40 + (i * 89) % 145;
      for (int l = 0; l < h; l += 4) {
        int w = min(40, int((l % max(h / 3, 1)) * .5 + l * .2));
        fill(dc, rect(x + 13 - w, 693 - h + l, 2 * w + 2, 5),
             RGB(19, 62 + i % 4 * 6, 84), 4);
      }
    }
    fill(dc, rect(35, 680, 1050, 35), RGB(126, 185, 211), 33);
    fill(dc, rect(35, 677, 1050, 25), RGB(204, 239, 250), 25);
    if (mode == 1) {
      for (auto d : drops) {
        int x = int(d.x), y = int(d.y);
        if (d.type == 1) {
          for (int k = 0; k < 22; k++) {
            int r = 13 - k / 2;
            fill(dc, rect(x - r, y - 20 + k * 2, r * 2, 3),
                 mix(text, blue, k / 22.));
          }
          fill(dc, rect(x - 17, y - 24, 34, 8), text, 8);
        } else if (d.type == 2)
          label(L"★", x - 26, y - 25, 52, 47, gold, 2, DT_CENTER);
        else {
          fill(dc, rect(x - 18, y - 12, 36, 32), red, 8);
          fill(dc, rect(x - 21, y - 17, 42, 10), RGB(253, 120, 136), 6);
          fill(dc, rect(x - 3, y - 17, 6, 37), gold);
          fill(dc, rect(x - 12, y - 23, 12, 8), gold, 9);
          fill(dc, rect(x, y - 23, 12, 8), gold, 9);
        }
      }
      for (auto p : sparks)
        fill(dc, rect(int(p.x), int(p.y), 5, 5), p.color, 6);
      if (shield > 0)
        label(L"★   Защита  " + to_wstring(int(ceil(shield))), 60, 100, 200, 40,
              gold, 3);
      int x = int(player);
      fill(dc, rect(x - 49, 673, 98, 14), shield > 0 ? gold : RGB(82, 141, 177),
           14);
      bird.draw(dc, x, 672 - int(hit > 0 ? abs(sin(hit * 14)) * 16 : 0), .95,
                clock, speed / 1200);
    } else {
      fill(dc, rect(230, 166, 660, 393), RGB(75, 126, 150), 52);
      fill(dc, rect(232, 168, 656, 389), RGB(13, 35, 59), 50);
      bird.draw(dc, 372, 440, 1.31, now(), sin(now() * 2) * .34);
      label(mode == 3   ? L"Счёт  " + to_wstring(score)
            : mode == 2 ? L"Пауза"
                        : L"Лови подарки!",
            482, 226, 380, 54, text, 2);
      label(L"Подарок  +10    ·    Звезда даёт щит", 482, 293, 385, 30, gold);
      label(L"Уклоняйся от сосулек. У тебя три жизни.", 482, 329, 386, 30);
      label(L"Мышь или ← →    ·    Пробел для паузы", 482, 364, 385, 30, muted);
      btn(81, 482, 425, 318, 55,
          mode == 3   ? L"Ещё раз"
          : mode == 2 ? L"Продолжить"
                      : L"Играть",
          true);
    }
  }
} game;
