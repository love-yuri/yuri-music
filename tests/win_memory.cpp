// 只有验证版编入，原生进程采样不触发工作集回收。
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <cstdint>

void memory_bytes(std::uint64_t &ws, std::uint64_t &committed, std::uint64_t &peak) {
  PROCESS_MEMORY_COUNTERS_EX info {};
  info.cb = sizeof info;
  if (
    GetProcessMemoryInfo(
      GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&info), sizeof info
    )
  ) {
    ws = info.WorkingSetSize;
    committed = info.PrivateUsage;
    peak = info.PeakWorkingSetSize;
  }
}
