// Times a program's window from process start, and samples CPU and memory at rest.
// The same code measures both apps, so any overhead it has applies to both.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;

public class OpenTiming {
    public double VisibleMs = -1, SettledMs = -1;
    public int Width, Height, Frames, Pid;
    public long Hwnd;
}
public class RestSample {
    public double CpuPercent, PrivateMB, PrivateWorkingSetMB;
    public int Processes;
}

public static class Probe {
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] struct BMI { public int Size, W, H; public short Planes, Bits; public int Comp, Img, X, Y, Used, Imp; public int Extra; }
    [DllImport("user32")] static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32")] static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32")] static extern bool SetProcessDPIAware();
    [DllImport("dwmapi")] static extern int DwmGetWindowAttribute(IntPtr h, int a, out int v, int n);
    [DllImport("gdi32")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
    [DllImport("gdi32")] static extern bool DeleteDC(IntPtr dc);
    [DllImport("gdi32")] static extern IntPtr CreateDIBSection(IntPtr dc, ref BMI b, uint use, out IntPtr bits, IntPtr sec, uint off);
    [DllImport("gdi32")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    [DllImport("gdi32")] static extern bool DeleteObject(IntPtr o);
    [DllImport("user32")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("winmm")] static extern uint timeBeginPeriod(uint ms);

    public static void Init() { SetProcessDPIAware(); timeBeginPeriod(1); }

    static IntPtr FindWindow(int pid, int minW, out RECT rect) {
        IntPtr best = IntPtr.Zero; long area = 0; RECT keep = new RECT();
        EnumWindows(delegate(IntPtr h, IntPtr l) {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p != pid || !IsWindowVisible(h)) return true;
            int cloaked = 0; DwmGetWindowAttribute(h, 14, out cloaked, 4);
            RECT r; GetWindowRect(h, out r);
            long a = (long)(r.R - r.L) * (r.B - r.T);
            if (cloaked == 0 && r.R - r.L >= minW && a > area) { area = a; best = h; keep = r; }
            return true;
        }, IntPtr.Zero);
        rect = keep; return best;
    }

    // Starts exe, then records its window (never the rest of the screen) until watchMs. "Settled" is the first
    // recorded frame that matches the last one in all but 3% of the sampled pixels, and stays that way.
    public static OpenTiming Open(string exe, string args, string workDir, int minW, int watchMs, string png) {
        OpenTiming t = new OpenTiming();
        ProcessStartInfo si = new ProcessStartInfo(exe, args); si.UseShellExecute = false; si.WorkingDirectory = workDir;
        Stopwatch sw = Stopwatch.StartNew();
        Process p = Process.Start(si); t.Pid = p.Id;
        RECT r = new RECT(); IntPtr h = IntPtr.Zero;
        while (h == IntPtr.Zero && sw.ElapsedMilliseconds < 8000 && !p.HasExited) {
            h = FindWindow(p.Id, minW, out r);
            if (h == IntPtr.Zero) System.Threading.Thread.Sleep(1);
        }
        Watch(t, sw, h, r, watchMs, png);
        return t;
    }

    [DllImport("user32", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, System.Text.StringBuilder s, int n);
    static List<IntPtr> Folders() {
        List<IntPtr> all = new List<IntPtr>();
        EnumWindows(delegate(IntPtr h, IntPtr l) {
            System.Text.StringBuilder s = new System.Text.StringBuilder(64); GetClassNameW(h, s, 64);
            int cloaked = 0; DwmGetWindowAttribute(h, 14, out cloaked, 4);
            if (s.ToString() == "CabinetWClass" && IsWindowVisible(h) && cloaked == 0) all.Add(h);
            return true;
        }, IntPtr.Zero);
        return all;
    }

    // The same for a folder window of Windows' Explorer. It belongs to the Explorer that is already running, so the new
    // window is told from those that were there before, and only that one may be closed again, with CloseFolder.
    public static OpenTiming OpenFolder(string path, int watchMs, string png) {
        OpenTiming t = new OpenTiming();
        List<IntPtr> before = Folders();
        ProcessStartInfo si = new ProcessStartInfo("explorer.exe", "\"" + path + "\""); si.UseShellExecute = false;
        Stopwatch sw = Stopwatch.StartNew();
        Process.Start(si);
        RECT r = new RECT(); IntPtr h = IntPtr.Zero;
        while (h == IntPtr.Zero && sw.ElapsedMilliseconds < 8000) {
            foreach (IntPtr w in Folders()) if (!before.Contains(w)) h = w;
            if (h == IntPtr.Zero) System.Threading.Thread.Sleep(1);
        }
        if (h != IntPtr.Zero) { GetWindowRect(h, out r); uint pid; GetWindowThreadProcessId(h, out pid); t.Pid = (int)pid; }
        Watch(t, sw, h, r, watchMs, png);
        return t;
    }
    public static void CloseFolder(OpenTiming t) { if (t.Hwnd != 0) PostMessageW(new IntPtr(t.Hwnd), 0x10, IntPtr.Zero, IntPtr.Zero); }

    static void Watch(OpenTiming t, Stopwatch sw, IntPtr h, RECT r, int watchMs, string png) {
        if (h == IntPtr.Zero) return;
        t.VisibleMs = sw.Elapsed.TotalMilliseconds; t.Hwnd = h.ToInt64();
        int w = r.R - r.L, hh = r.B - r.T; t.Width = w; t.Height = hh;
        IntPtr screen = GetDC(IntPtr.Zero), mem = CreateCompatibleDC(screen), bits;
        BMI b = new BMI(); b.Size = 40; b.W = w; b.H = -hh; b.Planes = 1; b.Bits = 32;
        IntPtr bmp = CreateDIBSection(screen, ref b, 0, out bits, IntPtr.Zero, 0), old = SelectObject(mem, bmp);
        List<double> times = new List<double>(); List<int[]> frames = new List<int[]>();
        int[] row = new int[w];
        while (sw.Elapsed.TotalMilliseconds < t.VisibleMs + watchMs) {
            PrintWindow(h, mem, 2); // the window's own picture, even when another window covers it
            double at = sw.Elapsed.TotalMilliseconds;
            int[] f = new int[(w / 5 + 1) * (hh / 5 + 1)]; int n = 0;
            for (int y = 0; y < hh; y += 5) {
                Marshal.Copy(new IntPtr(bits.ToInt64() + (long)y * w * 4), row, 0, w);
                for (int x = 0; x < w; x += 5) f[n++] = row[x];
            }
            times.Add(at); frames.Add(f);
            System.Threading.Thread.Sleep(2);
        }
        if (!string.IsNullOrEmpty(png)) using (System.Drawing.Bitmap img = new System.Drawing.Bitmap(w, hh, w * 4, System.Drawing.Imaging.PixelFormat.Format32bppRgb, bits)) img.Save(png);
        SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); ReleaseDC(IntPtr.Zero, screen);
        int[] last = frames[frames.Count - 1]; int first = frames.Count - 1;
        while (first > 0 && Differs(frames[first - 1], last) <= 0.03) first--;
        t.SettledMs = times[first]; t.Frames = frames.Count;
    }
    // Saves a picture of one window, even when others cover it.
    public static void Shot(long hwnd, string png) {
        RECT r; GetWindowRect(new IntPtr(hwnd), out r);
        using (System.Drawing.Bitmap img = new System.Drawing.Bitmap(r.R - r.L, r.B - r.T))
        using (System.Drawing.Graphics g = System.Drawing.Graphics.FromImage(img)) {
            IntPtr dc = g.GetHdc(); PrintWindow(new IntPtr(hwnd), dc, 2); g.ReleaseHdc(dc); img.Save(png);
        }
    }
    static double Differs(int[] a, int[] b) {
        int d = 0;
        for (int i = 0; i < a.Length; i++) {
            int x = a[i], y = b[i];
            int m = Math.Max(Math.Abs((x & 255) - (y & 255)), Math.Max(Math.Abs((x >> 8 & 255) - (y >> 8 & 255)), Math.Abs((x >> 16 & 255) - (y >> 16 & 255))));
            if (m > 12) d++;
        }
        return (double)d / a.Length;
    }

    public static bool Close(OpenTiming t) {
        Process p;
        try { p = Process.GetProcessById(t.Pid); } catch (ArgumentException) { return true; }
        PostMessageW(new IntPtr(t.Hwnd), 0x10, IntPtr.Zero, IntPtr.Zero);
        return p.WaitForExit(3000);
    }

    public static double CpuSeconds(int[] pids) {
        double s = 0; foreach (int id in pids) s += Process.GetProcessById(id).TotalProcessorTime.TotalSeconds; return s;
    }
}

