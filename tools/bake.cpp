#include <d3dcompiler.h>
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc, char **argv) {
  std::ifstream in(argv[1]);
  std::string code((std::istreambuf_iterator<char>(in)), {});
  std::ofstream o("temp.h");
  for (auto stage : {"vs", "ps"}) {
    ID3DBlob *b = nullptr, *errors = nullptr;
    auto hr = D3DCompile(code.data(), code.size(), nullptr, nullptr, nullptr,
                         stage, (std::string(stage) + "_4_0").c_str(),
                         D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &b, &errors);
    if (errors) {
      std::cerr << (char *)errors->GetBufferPointer();
      errors->Release();
    }
    if (FAILED(hr))
      return 1;
    o << "static const unsigned char " << stage << "[]={";
    for (size_t i = 0; i < b->GetBufferSize(); ++i)
      o << (unsigned)((BYTE *)b->GetBufferPointer())[i] << ",";
    o << "};\n";
    b->Release();
  }
  o.close();
  return !MoveFileExA("temp.h", "shader.h", MOVEFILE_REPLACE_EXISTING);
}
