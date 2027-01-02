export module lyrics_window:topmost;

#ifdef _WIN32
import win32;

constexpr win32::UINT_PTR kZOrderTimer = 1;     // 歌词窗口专用的定时器编号
constexpr win32::UINT kZOrderIntervalMs = 1000; // 全屏遮挡检查间隔

struct LyricsZOrder {
  win32::HWND lyrics;   // 歌词窗口
  win32::RECT screen;   // 歌词所在显示器的完整范围
  bool covered = false; // 是否有全屏窗口排在歌词之前
};

/**
 * 按 Z 序从前往后查找遮住歌词的全屏窗口。
 * @param window 当前枚举到的顶层窗口
 * @param data 本次检查的歌词窗口和显示器信息
 * @return 找到遮挡窗口或到达歌词窗口时停止枚举
 */
win32::BOOL check_fullscreen(const win32::HWND window, const win32::LPARAM data) {
  auto &order = *reinterpret_cast<LyricsZOrder *>(data);
  if (window == order.lyrics) return win32::kFalse;
  if (!win32::IsWindowVisible(window) || win32::IsIconic(window)) return win32::kTrue;

  win32::RECT bounds {};
  const auto &screen = order.screen;
  if (
    !win32::GetWindowRect(window, &bounds) || bounds.left > screen.left || bounds.top > screen.top
    || bounds.right < screen.right || bounds.bottom < screen.bottom
  ) {
    return win32::kTrue;
  }
  // 其他虚拟桌面上的窗口也可能带有可见标志。
  win32::DWORD cloaked = 0;
  win32::DwmGetWindowAttribute(window, win32::DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
  if (cloaked) return win32::kTrue;
  order.covered = true;
  return win32::kFalse;
}

/**
 * 仅在被全屏窗口盖住时恢复置顶，保留当前应用的输入焦点。
 * @param lyrics 歌词窗口
 */
void restore_lyrics_z_order(const win32::HWND lyrics) {
  if (!win32::IsWindowVisible(lyrics) || win32::IsIconic(lyrics)) return;
  win32::MONITORINFO monitor { sizeof(monitor) };
  const auto display = win32::MonitorFromWindow(lyrics, win32::kMonitorDefaultToNull);
  if (!display || !win32::GetMonitorInfoW(display, &monitor)) return;
  LyricsZOrder order { lyrics, monitor.rcMonitor };
  win32::EnumWindows(check_fullscreen, reinterpret_cast<win32::LPARAM>(&order));
  if (order.covered) {
    constexpr auto kFlags = win32::kSwpNoMove | win32::kSwpNoSize | win32::kSwpNoActivate;
    win32::SetWindowPos(lyrics, win32::hwnd_topmost(), 0, 0, 0, 0, kFlags);
  }
}

/**
 * 显示期间在窗口线程检查置顶顺序，暂停和停止播放时也能恢复。
 * @param lyrics 歌词窗口
 * @param shown 是否显示歌词
 */
export void watch_lyrics_z_order(const win32::HWND lyrics, const bool shown) {
  if (!shown) {
    win32::KillTimer(lyrics, kZOrderTimer);
    return;
  }
  restore_lyrics_z_order(lyrics);
  // 定时器绑定原生窗口，窗口销毁时由系统一并清理。
  const auto check = [](const win32::HWND hwnd, win32::UINT, win32::UINT_PTR, win32::DWORD) {
    restore_lyrics_z_order(hwnd);
  };
  win32::SetTimer(lyrics, kZOrderTimer, kZOrderIntervalMs, check);
}
#endif
