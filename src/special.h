#pragma once
array<float, 48> spectrum{};
array<string, 9> apps{};
const wchar_t *namesAI[] = {L"ChatGPT", L"Claude",      L"Gemini",
                            L"Grok",    L"DeepSeek",    L"Qwen",
                            L"Cursor",  L"Antigravity", L"Kimi"};
void appPaths(bool writing) {
  try {
    auto path = root / "apps.json";
    if (writing) {
      ofstream f(path, ios::binary);
      f << J(apps).dump(2);
    } else if (fs::exists(path))
      apps = readJ(path, 65536).get<array<string, 9>>();
  } catch (...) {
    apps = {};
  }
}
int iconAt(double x, double y, int w, int h) {
  double z = min(w / 1920., h / 1080.);
  if (z <= 0)
    return -1;
  for (int i = 0; i < 9; i++)
    if (abs((x - w * .5) / z - (i % 3 - 1) * 252) < 82 &&
        abs((y - h * .5) / z - (i / 3 - 1) * 238) < 82)
      return i;
  return -1;
}
bool isSpecial(const string &id) { return id == "cava" || id == "launch"; }
