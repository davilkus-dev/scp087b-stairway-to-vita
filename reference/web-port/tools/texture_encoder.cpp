// Offline native encoders. No part of this library is shipped to the browser.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include "vendor/rg_etc1.h"
#define STB_DXT_IMPLEMENTATION
#include "vendor/stb_dxt.h"

extern "C" {
void initialize_encoders() { rg_etc1::pack_etc1_block_init(); }

void encode_blocks(const unsigned char* rgba, int width, int height, int format,
                   unsigned char* output) {
  const int columns = (width + 3) / 4;
  const int rows = (height + 3) / 4;
  const int bytes = format == 3 ? 16 : 8; // 1=BC1, 3=BC3, 10=ETC1
  #pragma omp parallel for schedule(dynamic, 32)
  for (int block = 0; block < columns * rows; ++block) {
    unsigned char pixels[64];
    for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
      int sx = std::min(width - 1, (block % columns) * 4 + x);
      int sy = std::min(height - 1, (block / columns) * 4 + y);
      std::memcpy(pixels + (y * 4 + x) * 4, rgba + (sy * width + sx) * 4, 4);
      if (format == 10) pixels[(y * 4 + x) * 4 + 3] = 255;
    }
    if (format == 10) {
      rg_etc1::etc1_pack_params params;
      params.m_quality = rg_etc1::cHighQuality;
      params.m_dithering = false;
      rg_etc1::pack_etc1_block(output + block * bytes,
                            reinterpret_cast<unsigned int*>(pixels), params);
    } else {
      stb_compress_dxt_block(output + block * bytes, pixels, format == 3,
                            STB_DXT_HIGHQUAL);
    }
  }
}

int verify_etc_blocks(const unsigned char* data, int blocks) {
  int errors = 0;
  #pragma omp parallel for reduction(+:errors)
  for (int i = 0; i < blocks; ++i) {
    unsigned int rgba[16];
    if (!rg_etc1::unpack_etc1_block(data + i * 8, rgba)) ++errors;
  }
  return errors;
}
}
