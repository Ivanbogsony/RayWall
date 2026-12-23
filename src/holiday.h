#pragma once
struct Holiday {
  enum Action { Rest, Decorate, Oops, Tangle, Steal, Hat };
  Action action = Rest;
  unsigned seed = GetTickCount() ^ GetCurrentProcessId();
  int day = -1, hour = 0, minute = 0, second = 0, filled = 0, slot = 0,
      step = 0;
  double clockCheck = -1, previous = 0, started = 0, next = 4, lastMove = 0,
         woke = -100;
  float asleep = 0;
  POINT mouse{-9999, -9999};
  static constexpr int count = 8;
  array<int, count> locations{0, 1, 2, 3, 4, 5, 6, 7};
  bool dropped = false, first = true, hiddenCandy = false, story = true;
  bool returning() const { return filled == count; }
  int index() const { return min(count - 1, filled); }
  array<Action, 6> bag = {Decorate, Oops, Tangle, Steal, Hat, Decorate};
  struct Flake {
    float x, y, speed, drift, cs, sn, size, opacity;
  };
  array<Flake, 520> snow;
  unsigned roll() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
  }
  Holiday() {
    for (auto &f : snow) {
      auto r = [&]() { return float(roll() & 65535) / 65536; };
      float a = r(), b = r(), d = r(), k = r();
      f = {680 * a,
           422 * b,
           23 + 71 * d,
           6 + 9 * d,
           cosf(19 * b),
           sinf(19 * b),
           2.3f + 5.8f * d * d,
           .32f + .55f * d + .04f * k};
    }
  }
  void clockAt(const SYSTEMTIME &s) {
    int date = s.wYear * 10000 + s.wMonth * 100 + s.wDay;
    if (day < 0)
      filled = s.wHour / 3;
    day = date;
    hour = s.wHour;
    minute = s.wMinute;
    second = s.wSecond;
  }
  void tick(double time, POINT pos, bool valid, bool events) {
    if (time >= clockCheck) {
      SYSTEMTIME s{};
      GetLocalTime(&s);
      clockAt(s);
      clockCheck = time + .25;
    }
    float dt = float(clamp(time - previous, 0., .15));
    previous = time;
    if (valid && (pos.x != mouse.x || pos.y != mouse.y)) {
      if (asleep > .18f)
        woke = time;
      lastMove = time;
      mouse = pos;
    }
    if (events != story) {
      story = events;
      next = time + 4;
      lastMove = time;
    }
    double age = time - started;
    if (action != Rest &&
        age >= (action == Decorate || action == Oops ? 8. : 5.)) {
      if (action == Decorate || action == Oops) {
        filled += returning() ? -1 : (action == Decorate ? 1 : 0);
        dropped = action == Oops;
      }
      if (action == Steal)
        hiddenCandy = !hiddenCandy;
      action = Rest;
      next = time + 4 + (roll() % 460) * .01;
    }
    bool midnight = hour == 0 && minute == 0 && second < 40;
    bool nap = story && action == Rest && !midnight && time - lastMove > 95;
    asleep = clamp(asleep + dt * (nap ? .72f : -5.f), 0.f, 1.f);
    if (!story || nap || asleep > 0 || time - woke < 1.6 || time < next ||
        action != Rest)
      return;
    if (first) {
      first = false;
      action = Decorate;
    } else {
      if (!step)
        for (int j = 5; j > 0; j--)
          swap(bag[j], bag[roll() % (j + 1)]);
      action = bag[step];
      step = (step + 1) % 6;
    }
    if (dropped && action == Oops)
      action = Decorate;
    if (returning() && (action == Decorate || action == Oops))
      swap(locations[count - 1], locations[roll() % count]);
    slot = index();
    started = time;
  }
};
