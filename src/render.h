#pragma once
#include "scene.h"
#include "special.h"
struct Painter {
  GPU &g;
  Scene &scene;
  double time;
  float t, flame, swing, bottom;
  void quad(Mat m, float w, float h, C c, C fx = {0, 0, 0, 0},
            Tex *tex = nullptr, int mode = 0, C crop = {0, 0, 1, 1},
            C *end = nullptr) {
    Pt p[] = {m.p(0, 0), m.p(w, 0), m.p(0, h), m.p(w, h)};
    box(p, c, fx, tex, mode, crop, end);
  }
  void box(Pt *p, C c, C fx, Tex *tex, int mode, C crop, C *end = nullptr,
           Pt *uv = nullptr) {
    auto v = g.get(tex, mode);
    for (int i : {0, 1, 2, 2, 1, 3}) {
      float u = float(i % 2), a = float(i / 2);
      Pt q = uv ? uv[i] : Pt{u, a};
      Pt st = tex ? Pt{(crop.r + u * crop.b) / tex->w,
                       (crop.g + a * crop.a) / tex->h}
                  : q;
      *v++ = {p[i], st, q, end && a ? *end : c, fx};
    }
  }
  void parts(Node &n, Mat m, C c) {
    float ratio =
        scene.density[cfg.quality] * (n.k == SNOW ? cfg.snow * .01f : 1.f);
    int i = 0;
    for (auto [a, b, u, d] : n.particles) {
      if (i >= n.count * ratio)
        break;
      float x = a * n.w, y = b * n.h, r = n.size * (.4f + .62f * u),
            alpha = c.a;
      int kind = 2;
      if (n.k == SNOW) {
        x = fmodf(x +
                      (21 * sinf(t * .57f + 6 * b) + t * (6 + u * 8)) *
                          cfg.wind * .01f +
                      n.w * 100,
                  n.w);
        y = fmodf(y + t * n.speed * (.55f + i % 3 * .46f) * (d * .52f + .77f),
                  n.h);
        r = (.58f + i % 3 * .68f) * (.67f + u * .55f) * n.size * .5f;
        alpha *= min({1.f, x / 3, y / 4, (n.w - x) / 3, (n.h - y) / 4}) *
                 (.5f + .46f * u);
      } else if (n.k == STARS)
        alpha *= .2f + .8f * powf(.5f + .5f * sinf(t * (.7f + d) + a * 47), 5);
      else if (n.k == SMOKE) {
        float q = fmodf(a + t * .074f, 1);
        y = -q * n.h;
        x += 20 * sinf(q * 5 + t);
        alpha *= sinf(q * 3.14159f);
        r = n.size * (10 + q * 28);
        kind = 3;
      } else {
        float q = fmodf(a + t * (.33f + u * .39f), 1);
        x = n.w * b + 12 * sinf(q * 7 + u * 34);
        y = -q * n.h * (.6f + .4f * u);
        alpha *= powf(sinf(q * 3.14159f), 2);
        r *= .55f;
      }
      auto col = c;
      col.a = alpha;
      quad(m * T(x - r, y - r), 2 * r, (n.k == SPARKS ? 3 : 2) * r, col,
           {float(kind)}, nullptr, n.screen);
      i++;
    }
  }
  void rock(Node &n, Mat m, C col) {
    float s = sinf(t * n.rate + .08f * sinf(t * .59f)), si = sinf(n.amp * s),
          co = cosf(n.amp * s);
    auto section = [&](float x, float y, float z, float lift) {
      float h = n.h - 6 - y + lift, dep = z * co + h * si, d = dep - z,
            k = (3510 - z) / (3510 - dep);
      return C{n.w * .5f + (x - n.w * .5f) * k + d * .189f + si * 42,
               (-h * co + z * si + .195f * d) * k, k};
    };
    auto row = [&](C p) {
      auto [x, y, k, _] = section(0, p.r, p.g, p.b);
      return array<Pt, 2>{m.p(x, y), m.p(x + n.w * k, y)};
    };
    C prev = n.points.front();
    auto last = row(prev);
    for (size_t i = 1; i < n.points.size(); i++) {
      auto a = n.points[i - 1], b = n.points[i];
      int steps = int(ceilf((b.r - a.r) / 16));
      for (int j = 1; j <= steps; j++) {
        float f = float(j) / steps;
        C v = {lerp(a.r, b.r, f), lerp(a.g, b.g, f), lerp(a.b, b.b, f)};
        auto next = row(v);
        Pt p[] = {last[0], last[1], next[0], next[1]};
        box(p, col, n.mask, n.tex, 0,
            {0, prev.r * n.tex->h / n.h, float(n.tex->w),
             (v.r - prev.r) * n.tex->h / n.h});
        prev = v;
        last = next;
      }
    }
    swing = s;
    for (auto &child : n.children) {
      auto u = child.attach;
      float lift = 0;
      for (size_t i = 1; i < n.points.size(); i++) {
        auto a = n.points[i - 1], b = n.points[i];
        if (u.g >= a.r && u.g <= b.r)
          lift = lerp(a.b, b.b, (u.g - a.r) / (b.r - a.r));
      }
      auto [x, y, k, z] = section(u.r, u.g, u.b, lift);
      Mat a =
          child.fixed ? m * T(x, y + child.bounce * (1.1f - s)) * Z(k, k) : m;
      if (child.bright)
        a = a * Mat{1, 0, -.019f * s, 1 + .05f * s};
      else if (child.fixed)
        a = a * R(-.012f * s);
      draw(child, a, col.a, false);
    }
  }
  void draw(Node &n, Mat parent, float alpha, bool bird) {
    bird |= n.role == "bird";
    float v[] = {n.x,     n.floor ? min(n.y, bottom - 34) : n.y,
                 n.angle, n.sx,
                 n.sy,    n.alpha};
    for (auto &a : n.tracks) {
      float q = a.sample(bird ? time * (cfg.activity == 0   ? .79
                                        : cfg.activity == 2 ? 1.18
                                                            : 1)
                              : time);
      if (a.key >= 3)
        v[a.key] *= q;
      else
        v[a.key] += q;
    }
    Mat m = parent * T(v[0] + n.pivot.x, v[1] + n.pivot.y) *
            R(v[2] * .017453293f) * Mat{v[3], n.shear.y, n.shear.x, v[4]} *
            T(-n.pivot.x, -n.pivot.y);
    C c = n.color;
    c.a = v[5] * alpha;
    if (n.role == "light" || n.role == "warm") {
      c.a *= (n.role == "light" ? cfg.light : cfg.warm) * .01f;
      if (n.rate > 0)
        c.a *= .84f + cfg.flicker * .01f *
                          (.36f * sinf(t * n.rate + n.phase) +
                           .12f * sinf(t * 1.72f * n.rate + n.phase));
    }
    c.a = clamp(c.a, 0.f, 1.f);
    if (c.a < .0001f)
      return;
    switch (n.k) {
    case GROUP:
      for (auto &child : n.children)
        draw(child, m, c.a, bird);
      break;
    case ROCKER:
      rock(n, m, c);
      break;
    case IMAGE: {
      quad(m, n.w, n.h, c, n.mask, n.tex, n.screen, n.crop);
      if (n.bright) {
        C crop = n.crop;
        crop.g += n.bright;
        c.a *= clamp(.03f + .74f * flame + .14f * swing, 0.f, .91f);
        quad(m, n.w, n.h, c, n.mask, n.tex, 0, crop);
      }
      if (bird) {
        auto fx = n.mask;
        fx.r = 7;
        fx.g = flame;
        fx.b = swing;
        fx.a = 0;
        if (n.mask.a == 0)
          quad(m, n.w, n.h, {1, 1, 1, c.a}, fx, n.tex, 1, n.crop);
      }
      break;
    }
    case FIRE: {
      for (size_t i = 1; i < n.points.size(); i++) {
        auto a = n.points[i - 1], b = n.points[i];
        Pt q[] = {{a.r / n.w, 0},
                  {b.r / n.w, 0},
                  {a.r / n.w, a.g / n.h},
                  {b.r / n.w, b.g / n.h}};
        Pt p[] = {m.p(a.r, 0), m.p(b.r, 0), m.p(a.r, a.g), m.p(b.r, b.g)};
        box(p, c, {6, t}, nullptr, 1, {}, nullptr, q);
      }
      break;
    }
    case SNOW:
    case STARS:
    case SPARKS:
    case SMOKE:
      parts(n, m, c);
      break;
    case LINE:
    case POLYGON: {
      auto a = n.points[0];
      for (size_t i = 1; i < n.points.size(); i++) {
        auto b = n.points[i];
        if (n.k == LINE) {
          float d = hypotf(b.r - a.r, b.g - a.g);
          quad(m * T(a.r, a.g) * R(atan2f(b.g - a.g, b.r - a.r)) *
                   T(0, -n.size / 2),
               d, n.size, c, {0}, nullptr, n.screen);
          a = b;
        } else if (i > 1) {
          auto out = g.get(nullptr, n.screen, 3);
          for (auto pt : {a, n.points[i - 1], b})
            *out++ = {m.p(pt.r, pt.g), {}, {}, c, {0}};
        }
      }
      break;
    }
    case LINEAR: {
      C end = n.to;
      end.a = c.a;
      quad(m, n.w, n.h, c, {0}, nullptr, n.screen, {}, &end);
      break;
    }
    case RADIAL:
      quad(m, n.w, n.h, c, {5, n.to.r, n.to.g, n.to.b}, nullptr, n.screen);
      break;
    case ROUNDRECT:
      quad(m, n.w, n.h, c, {4, n.w, n.h, min({n.radius, n.w / 2, n.h / 2})},
           nullptr, n.screen);
      break;
    default:
      if (n.k == GLOW && cfg.quality == 0)
        c.a *= .76f;
      quad(m, n.w, n.h, c,
           {n.k == GLOW        ? 3.f
            : n.k == RECTANGLE ? 0.f
                               : 2.f},
           nullptr, n.screen);
    }
  }
  #include "party.h"
#include "polar.h"
  #include "tinsel.h"
  void frame() {
    t = float(fmod(time, 65536));
    if(isSpecial(scene.info.id)){polar();return;}
    flame = (.51f + cfg.flicker * .01f *
                        (.12f * sinf(t * 5) + .07f * sinf(t * 11.2f))) *
            cfg.warm * .01f;
    if(scene.info.id=="vibe" || scene.info.id=="planet"){
      g.begin();
      if(g.cpu) fill(g.cpu->screen.begin(),g.cpu->screen.end(),0xff000000u);
      else {float black[4]={0,0,0,1};g.ctx->ClearRenderTargetView(g.target.Get(),black);}
      party();
      g.end();
      return;
    }
    float x = g.W / scene.w, y = g.H / scene.h,
          z = scene.contain ? min(x, y) : min(max(x, y), y * 1.272f);
    float dx = (g.W - scene.w * z) * (g.W > scene.w * z ? .5f : scene.focus.x),
          dy = (g.H - scene.h * z) * scene.focus.y;
    bottom = (g.H - dy) / z;
    Mat m = T(-1, 1) * Z(2.f / g.W, -2.f / g.H) * T(dx, dy) * Z(z, z);
    g.begin();
    auto& first=scene.layers.front();
    bool copied=g.cpu&&first.k==IMAGE&&first.tex->sw==g.W&&first.tex->sh==g.H&&first.x==0&&first.y==0&&first.w==scene.w&&first.h==scene.h&&first.crop.b==first.tex->w&&first.crop.a==first.tex->h&&first.alpha==1&&first.tracks.empty()&&first.angle==0&&first.sx==1&&first.sy==1;
    if(g.cpu){
       if(copied)memcpy(g.cpu->screen.data(),first.tex->pixels.data(),g.cpu->screen.size()*4);
       else fill(g.cpu->screen.begin(),g.cpu->screen.end(),0xff100917u);
    }
    if(scene.info.id=="tinsel"){ tinsel(m,z,dx,dy,copied);g.end();return; }
    for (auto &n : scene.layers)if(!copied||&n!=&first)draw(n,m,1,false);
    g.end();
  }
};
