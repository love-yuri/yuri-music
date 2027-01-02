#pragma once

/** 仅用于验证 BASS 流生命周期和画布绘制，不含音乐。 */
inline void write_silence() {
  // 16 位单声道 PCM，30 秒全零采样，既不访问远端音源也不修改系统音量。
  constexpr std::uint32_t bytes = 8000 * 2 * 30;
  std::ofstream file("silence.wav", std::ios::binary);
  const auto n32 = [&](std::uint32_t n) {
    file.write(reinterpret_cast<const char *>(&n), 4);
  };
  file << "RIFF";
  n32(36 + bytes);
  file << "WAVEfmt ";
  n32(16);
  n32(0x00010001);
  n32(8000);
  n32(16000);
  n32(0x00100002);
  file << "data";
  n32(bytes);
  file << std::string(bytes, '\0');
  file.close();
}
