using System;
using System.Runtime.InteropServices;

// 仅调整本轮创建的测试进程，保持相同客户区大小，不抢焦点。
public static class MusicPerfWindow {
    [StructLayout(LayoutKind.Sequential)]
    public struct Rect {
        public int left, top, right, bottom;
        public int Width => right - left;
        public int Height => bottom - top;
    }

    private delegate bool WindowCallback(IntPtr window, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(WindowCallback fn, IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr hwnd, out Rect rect);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr hwnd, out Rect rect);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int hgt, uint flags);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr w, IntPtr l);

    public static IntPtr Find(int process) {
        IntPtr result = IntPtr.Zero;
        EnumWindows((h,d) => {
            uint id;
            GetWindowThreadProcessId(h, out id);
            if (id == process && Client(h).Width > 400 && Client(h).Height > 300) {
                result = h;
                return false;
            }
            return true;
        }, IntPtr.Zero);
        return result;
    }

    public static Rect Client(IntPtr h) {
        Rect rect;
        GetClientRect(h, out rect);
        return rect;
    }

    public static bool Resize(IntPtr h) {
        Rect outer;
        if (!GetWindowRect(h, out outer)) return false;
        var c = Client(h);
        return SetWindowPos(h, new IntPtr(1), 0, 0, 1080 + outer.Width - c.Width,
                            740 + outer.Height - c.Height, 0x12);
    }

    // 在屏幕外显示当前测试进程的窗口以走实际交换链，不移动鼠标，不抢占焦点。
    public static bool ShowForTest(IntPtr h, int process) {
        uint id;
        GetWindowThreadProcessId(h, out id);
        Rect outer;
        if (id != process || !GetWindowRect(h, out outer)) return false;
        var c = Client(h);
        int dpi = (int)GetDpiForWindow(h);
        return SetWindowPos(h, new IntPtr(1), -24576, -24576,
                            1080 * dpi / 96 + outer.Width - c.Width,
                            740 * dpi / 96 + outer.Height - c.Height, 0x50);
    }

    // 直接投递到测试窗口，按下卡片后在空白处抬起。无点击和导航。
    public static bool Press(IntPtr h, int process, int x, int y, bool down) {
        uint id;
        GetWindowThreadProcessId(h, out id);
        int dpi = (int)GetDpiForWindow(h);
        var point = new IntPtr(((y * dpi / 96) << 16) | (x * dpi / 96));
        return id == process && PostMessageW(h, down ? 0x201u : 0x202u, down ? new IntPtr(1) : IntPtr.Zero, point);
    }

    public static void Close(IntPtr h, int process) {
        uint id;
        GetWindowThreadProcessId(h, out id);
        if (id == process) PostMessageW(h, 0x10, IntPtr.Zero, IntPtr.Zero);
    }
}
