#pragma once
#include <windows.h>
#ifdef __SSE2__
#include <emmintrin.h>
#endif
#include "json.hpp"
#include "shader.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <commctrl.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <psapi.h>
#include <set>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <wtsapi32.h>
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
using J = nlohmann::json;
using namespace std;
using P = fs::path;
using Clock = chrono::steady_clock;
double now() {
  return chrono::duration<double>(Clock::now().time_since_epoch()).count();
}
wstring wide(string s) {
  int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(),
                              int(s.size()), nullptr, 0);
  wstring a(n, 0);
  if (n)
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()),
                        a.data(), n);
  return a;
}
void check(bool a, string s) {
  if (!a)
    throw runtime_error(s);
}
void hr(HRESULT r, const char *s) {
  if (FAILED(r)) {
    char b[32];
    sprintf(b, " (0x%08lx)", (long)r);
    throw runtime_error(string(s) + b);
  }
}
P home, root;
struct Settings {
  int quality = 1, cap = 30, snow = 100, wind = 100, light = 100, flicker = 100,
      warm = 100, activity = 1, motion = 100;
  bool ultra = false, automatic = true, minimized = false, dance = true, applied = false, hardware=true;
  int tileSize=100, drift=100, spin=100, neon=100, flakes=65, models=1023;
  bool collide=true, interact=true, festive=true, fireworks=true, countdown=true, story=true;
  array<int,6> orbit={100,100,100,100,100,100};
  array<int,4> holiday={100,100,100,100};
  bool candyLook=true, antics=true,dual=true;
  bool pilot=true, tracking=true, beatSound=false, movieSound=false;
  string id = "planet", secondId;
  NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Settings, quality, cap, snow,
                                              wind, light, flicker, warm,
                                              activity, motion, automatic,
                                              minimized, dance, applied, id,hardware,
                                              tileSize, drift, spin, neon, flakes, models,
                                              collide, interact, festive, fireworks, countdown, story,orbit,pilot,tracking,beatSound,movieSound,ultra,holiday,candyLook,antics,dual,secondId)
} cfg;
bool plain(P f) {
  auto a = GetFileAttributesW(f.c_str());
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}
J readJ(P p, size_t limit = 524288) {
  check(plain(p) && fs::is_regular_file(p) && fs::file_size(p) <= limit,
        "Файл отсутствует или слишком большой: " + p.filename().string());
  ifstream f(p, ios::binary);
  string s(limit + 1, ' ');
  f.read(s.data(), s.size());
  check(size_t(f.gcount()) <= limit, "Размер JSON");
  s.resize(f.gcount());
  try {
    return J::parse(s, [](int d, J::parse_event_t, J &) {
      check(d <= 32, "Слишком глубокий JSON");
      return true;
    });
  } catch (const J::exception &e) {
    throw runtime_error(p.filename().string() + ": ошибка JSON " +
                        to_string(e.id));
  }
}
bool safe(string s) {
  return !s.empty() && s.size() <= 60 &&
         s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") ==
             string::npos;
}
string str(const J &j, string k, string d = "") {
  if (!j.contains(k))
    return d;
  check(j[k].is_string(), "Ожидался текст: " + k);
  string v = j[k];
  check(v.size() <= 512 && v.find('\0') == string::npos,
        "Некорректное поле: " + k);
  return v;
}
float number(const J &v, float lo = -8192, float hi = 8192) {
  check(v.is_number(), "Ожидалось число");
  float a = v.get<float>();
  check(isfinite(a) && a >= lo && a <= hi, "Число вне диапазона");
  return a;
}
float num(const J &j, string k, float d = 0, float lo = -8192,
          float hi = 8192) {
  if (!j.contains(k))
    return d;
  try {
    return number(j[k], lo, hi);
  } catch (...) {
    throw runtime_error("Вне диапазона: " + k);
  }
}
int integer(const J &j, string k, int d, int lo, int hi) {
  float v = num(j, k, d, lo, hi);
  check(v == int(v), k + ": ожидалось целое число");
  return int(v);
}
struct Pt {
  float x = 0, y = 0;
};
struct C {
  float r = 1, g = 1, b = 1, a = 1;
};
struct Mat {
  float a = 1, b = 0, c = 0, d = 1, x = 0, y = 0;
  Pt p(float u, float v) const {
    return {x + u * a + v * c, y + u * b + v * d};
  }
  Mat operator*(Mat m) const {
    auto q = p(m.x, m.y);
    return {a * m.a + c * m.b,
            b * m.a + d * m.b,
            a * m.c + c * m.d,
            b * m.c + d * m.d,
            q.x,
            q.y};
  }
};
Mat T(float x, float y) { return {1, 0, 0, 1, x, y}; }
Mat Z(float a, float b) { return {a, 0, 0, b}; }
Mat R(float a) { return {cosf(a), sinf(a), -sinf(a), cosf(a)}; }
struct Tex {
  ComPtr<ID3D11ShaderResourceView> view;
  UINT w, h;
  int sw=0,sh=0;
  vector<UINT> pixels;
};
struct Vertex {
  Pt p, uv, q;
  C col, fx;
};
#include "software.h"
struct GPU {
  HWND output;
  HWND mirror=nullptr;
  ComPtr<IDXGISwapChain> mirrorSwap;
  ComPtr<ID3D11Texture2D> original,copyTarget;
  HWND cursorWindow(POINT pt)const{
    RECT rect{};
    return mirror&&GetWindowRect(mirror,&rect)&&PtInRect(&rect,pt)?mirror:output;
  }
  void setMirror(HWND win){
    if(cpu){cpu->mirror=mirror=win;return;}
    DXGI_SWAP_CHAIN_DESC desc{};
    hr(swap->GetDesc(&desc),"DXGI desc");
    desc.OutputWindow=win;
    ComPtr<IDXGIFactory> factory;
    hr(swap->GetParent(IID_PPV_ARGS(&factory)),"DXGI factory");
    ComPtr<IDXGISwapChain> chain;
    hr(factory->CreateSwapChain(dev.Get(),&desc,&chain),"DXGI secondary");
    hr(chain->GetBuffer(0,IID_PPV_ARGS(&copyTarget)),"DXGI secondary buffer");
    hr(swap->GetBuffer(0,IID_PPV_ARGS(&original)),"DXGI primary buffer");
    mirrorSwap=chain;mirror=win;
  }
  unique_ptr<Surface> cpu;
  ComPtr<ID3D11Device> dev;
  ComPtr<ID3D11DeviceContext> ctx;
  ComPtr<IDXGISwapChain> swap;
  ComPtr<ID3D11RenderTargetView> target;
  ComPtr<ID3D11VertexShader> vs1;
  ComPtr<ID3D11PixelShader> ps1;
  ComPtr<ID3D11InputLayout> layout;
  ComPtr<ID3D11Buffer> vb;
  ComPtr<ID3D11BlendState> blends[2];
  ComPtr<ID3D11SamplerState> sample1;
  ComPtr<ID3D11RasterizerState> raster;
  int W, H;
  wstring adapter;
  static constexpr UINT N = 2048;
  UINT count = 0;
  Vertex *buf = nullptr;
  Tex *tex = nullptr;
  int mode = 0;
  GPU(HWND win, int w, int h, int nativeMovie=0) : output(win), W(w), H(h) {
    if(!win||!cfg.hardware){
      double budget=nativeMovie ? (nativeMovie==1004?1920.*1080:1280.*720) : 960.*540;
      if(win && double(w)*h > budget){
        double scale=sqrt(budget/(double(w)*h));
        W=max(1,int(round(w*scale))); H=max(1,int(round(h*scale)));
      }
      adapter=L"CPU · "+to_wstring(W)+L"×"+to_wstring(H)+L" · 15 FPS";
      cpu=make_unique<Surface>(win,W,H);return;
    }
    // A windowed DXGI discard chain scales the render surface to the client.
    if(cfg.ultra && win && !(GetWindowLongPtr(win,GWL_STYLE)&WS_CAPTION)){
      double factor=min(3840./w,2160./h);
      if(factor>1){W=w=int(round(w*factor)); H=h=int(round(h*factor));}
    }
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferDesc.Width = w;
    sd.BufferDesc.Height = h;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 1;
    sd.OutputWindow = win;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    hr(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                     D3D11_CREATE_DEVICE_SINGLETHREADED,
                                     nullptr, 0, D3D11_SDK_VERSION, &sd, &swap,
                                     &dev, nullptr, &ctx),
       "Direct3D 11: аппаратное устройство");
    ComPtr<IDXGIDevice> dx;
    ComPtr<IDXGIAdapter> ad;
    DXGI_ADAPTER_DESC desc = {};
    if (SUCCEEDED(dev.As(&dx)) && SUCCEEDED(dx->GetAdapter(&ad)) &&
        SUCCEEDED(ad->GetDesc(&desc)))
      adapter = desc.Description;
    ComPtr<ID3D11Texture2D> b;
    hr(swap->GetBuffer(0, IID_PPV_ARGS(&b)), "DXGI");
    hr(dev->CreateRenderTargetView(b.Get(), nullptr, &target), "Буфер");
    hr(dev->CreateVertexShader(vs, sizeof vs, nullptr, &vs1), "VS");
    hr(dev->CreatePixelShader(ps, sizeof ps, nullptr, &ps1), "PS");
    D3D11_INPUT_ELEMENT_DESC el[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 8},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 40}};
    hr(dev->CreateInputLayout(el, 4, vs, sizeof vs, &layout), "Вершины");
    D3D11_BUFFER_DESC bd = {sizeof(Vertex) * N, D3D11_USAGE_DYNAMIC,
                            D3D11_BIND_VERTEX_BUFFER, D3D11_CPU_ACCESS_WRITE};
    hr(dev->CreateBuffer(&bd, nullptr, &vb), "VB");
    for (int k = 0; k < 2; k++) {
      D3D11_BLEND_DESC bs = {};
      auto &a = bs.RenderTarget[0];
      a.BlendEnable = TRUE;
      a.SrcBlend = a.SrcBlendAlpha = D3D11_BLEND_ONE;
      a.DestBlend = k ? D3D11_BLEND_INV_SRC_COLOR : D3D11_BLEND_INV_SRC_ALPHA;
      a.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
      a.BlendOp = a.BlendOpAlpha = D3D11_BLEND_OP_ADD;
      a.RenderTargetWriteMask = 15;
      hr(dev->CreateBlendState(&bs, &blends[k]), "Смешивание");
    }
    D3D11_SAMPLER_DESC ss = {};
    ss.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    ss.AddressU = ss.AddressV = ss.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    ss.MaxLOD = 10;
    ss.ComparisonFunc = D3D11_COMPARISON_NEVER;
    hr(dev->CreateSamplerState(&ss, &sample1), "Фильтр");
    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    hr(dev->CreateRasterizerState(&rd, &raster), "Растеризация");
    D3D11_VIEWPORT viewport = {0, 0, float(w), float(h), 0, 1};
    ctx->RSSetViewports(1, &viewport);
    ctx->RSSetState(raster.Get());
    ctx->VSSetShader(vs1.Get(), 0, 0);
    ctx->PSSetShader(ps1.Get(), 0, 0);
    ctx->PSSetSamplers(0, 1, sample1.GetAddressOf());
    ctx->IASetInputLayout(layout.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    UINT step = sizeof(Vertex), off = 0;
    ctx->IASetVertexBuffers(0, 1, vb.GetAddressOf(), &step, &off);
  }
  ~GPU() {
    if (ctx) {
      ctx->ClearState();
      ctx->Flush();
    }
  }
  void begin() {
    if(cpu)return;
    ctx->OMSetRenderTargets(1, target.GetAddressOf(), 0);
    float dark[] = {.05f, .025f, .055f, 1};
    ctx->ClearRenderTargetView(target.Get(), dark);
  }
  void flush() {
    if (!count)
      return;
    if(cpu){
      cpu->submit(count,tex,mode);
      count=0;buf=nullptr;return;
    }
    ctx->Unmap(vb.Get(), 0);
    ID3D11ShaderResourceView *v = tex ? tex->view.Get() : nullptr;
    ctx->PSSetShaderResources(0, 1, &v);
    ctx->OMSetBlendState(blends[mode].Get(), nullptr, ~0u);
    ctx->Draw(count, 0);
    count = 0;
    buf = nullptr;
  }
  Vertex *get(Tex *t, int blend, UINT n = 6) {
    if (count && ((t && t != tex) || blend != mode || count + n > N))
      flush();
    if (!count) {
      if(cpu)buf=cpu->batch.data();else{
      D3D11_MAPPED_SUBRESOURCE m;
      hr(ctx->Map(vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m), "Map");
      buf = (Vertex *)m.pData;
      }
      tex = t;
      mode = blend;
    }
    count += n;
    return buf + count - n;
  }
  void end() {
    flush();
    tex = nullptr;
    if(cpu){cpu->present();return;}
    ID3D11ShaderResourceView *v = nullptr;
    ctx->PSSetShaderResources(0, 1, &v);
    if(mirrorSwap){
      ctx->OMSetRenderTargets(0,nullptr,nullptr);
      ctx->CopyResource(copyTarget.Get(),original.Get());
      hr(mirrorSwap->Present(0,0),"Secondary Present");
    }
    hr(swap->Present(0, 0), "Present");
  }
};


