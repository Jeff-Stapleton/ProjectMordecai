#!/usr/bin/env python3
"""Shared Windows DPI awareness and capture-resolution preflight.

Call ``make_dpi_aware`` at every playtest/capture process entry point before any
window or coordinate API. The call is idempotent for the life of the process and
is a no-op outside Windows.
"""

import contextlib
import os
import sys
import threading
import time


MIN_CAPTURE_SIZE = (1920, 1080)
DEFAULT_DPI = 96
CONSOLE_CLASSES = {
    "ConsoleWindowClass",
    "PseudoConsoleWindow",
    "CASCADIA_HOSTING_WINDOW_CLASS",
}
GW_OWNER = 4
MONITOR_DEFAULTTOPRIMARY = 1
MONITOR_DEFAULTTONEAREST = 2

_awareness_lock = threading.Lock()
_awareness_initialized = False
_awareness_result = None


class CapturePreflightError(RuntimeError):
    """Marketing media cannot satisfy the minimum capture contract."""

    def __init__(self, message, environment=None):
        super().__init__(message)
        self.environment = environment or {}


class WindowsDpiBackend:
    """Lazy ctypes adapter, separated so offline tests need no Win32 APIs."""

    def make_per_monitor_aware(self):
        import ctypes

        # Windows 10+: per-monitor v2 handles mixed-DPI window moves as well.
        try:
            user32 = ctypes.WinDLL("user32", use_last_error=True)
            fn = user32.SetProcessDpiAwarenessContext
            fn.argtypes = [ctypes.c_void_p]
            fn.restype = ctypes.c_bool
            if fn(ctypes.c_void_p(-4)):  # DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
                return "per-monitor-v2"
            if ctypes.get_last_error() == 5:  # ERROR_ACCESS_DENIED: already selected
                return "already-set"
        except (AttributeError, OSError):
            pass

        # Windows 8.1 fallback.
        try:
            shcore = ctypes.WinDLL("shcore", use_last_error=True)
            fn = shcore.SetProcessDpiAwareness
            fn.argtypes = [ctypes.c_int]
            fn.restype = ctypes.c_long
            hr = int(fn(2))  # PROCESS_PER_MONITOR_DPI_AWARE
            if hr == 0:
                return "per-monitor"
            if hr & 0xFFFFFFFF == 0x80070005:  # E_ACCESSDENIED
                return "already-set"
        except (AttributeError, OSError):
            pass

        # Vista/Windows 7 fallback: system-aware is better than virtualization.
        try:
            user32 = ctypes.WinDLL("user32", use_last_error=True)
            fn = user32.SetProcessDPIAware
            fn.argtypes = []
            fn.restype = ctypes.c_bool
            if fn():
                return "system"
            if ctypes.get_last_error() == 5:
                return "already-set"
        except (AttributeError, OSError):
            pass
        return "unaware"


def make_dpi_aware(platform_name=None, backend=None):
    """Set per-monitor awareness once; return the stable process awareness label."""
    global _awareness_initialized, _awareness_result

    platform_name = sys.platform if platform_name is None else platform_name
    with _awareness_lock:
        if _awareness_initialized:
            return _awareness_result
        if platform_name != "win32":
            result = "not-windows"
        else:
            result = (backend or WindowsDpiBackend()).make_per_monitor_aware()
        _awareness_result = result
        _awareness_initialized = True
        return result


@contextlib.contextmanager
def _isolated_awareness_for_test():
    """Temporarily isolate the process singleton for offline fake-backend tests."""
    global _awareness_initialized, _awareness_result
    with _awareness_lock:
        previous = (_awareness_initialized, _awareness_result)
        _awareness_initialized, _awareness_result = False, None
    try:
        yield
    finally:
        with _awareness_lock:
            _awareness_initialized, _awareness_result = previous


def _size(value):
    if not (isinstance(value, (list, tuple)) and len(value) >= 2):
        return None
    try:
        width, height = int(value[0]), int(value[1])
    except (TypeError, ValueError):
        return None
    return (width, height) if width > 0 and height > 0 else None


def _size_text(value):
    value = _size(value)
    return f"{value[0]}x{value[1]}" if value else "unknown"


class WindowsCaptureBackend:
    """Find a packaged-game window and report physical client/monitor metrics."""

    def __init__(self):
        import ctypes
        from ctypes import wintypes

        self.ctypes = ctypes
        self.wt = wintypes
        self.user32 = ctypes.WinDLL("user32", use_last_error=True)
        self.shcore = None
        try:
            self.shcore = ctypes.WinDLL("shcore", use_last_error=True)
        except OSError:
            pass

        class MonitorInfoExW(ctypes.Structure):
            _fields_ = [
                ("cbSize", wintypes.DWORD),
                ("rcMonitor", wintypes.RECT),
                ("rcWork", wintypes.RECT),
                ("dwFlags", wintypes.DWORD),
                ("szDevice", wintypes.WCHAR * 32),
            ]

        self.MonitorInfoExW = MonitorInfoExW
        self.WNDENUMPROC = ctypes.WINFUNCTYPE(
            wintypes.BOOL, wintypes.HWND, wintypes.LPARAM
        )

        u = self.user32
        u.EnumWindows.argtypes = [self.WNDENUMPROC, wintypes.LPARAM]
        u.EnumWindows.restype = wintypes.BOOL
        u.IsWindowVisible.argtypes = [wintypes.HWND]
        u.IsWindowVisible.restype = wintypes.BOOL
        u.GetWindow.argtypes = [wintypes.HWND, wintypes.UINT]
        u.GetWindow.restype = wintypes.HWND
        u.GetWindowThreadProcessId.argtypes = [
            wintypes.HWND,
            ctypes.POINTER(wintypes.DWORD),
        ]
        u.GetWindowThreadProcessId.restype = wintypes.DWORD
        u.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        u.GetClassNameW.restype = ctypes.c_int
        u.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
        u.GetClientRect.restype = wintypes.BOOL
        u.MonitorFromWindow.argtypes = [wintypes.HWND, wintypes.DWORD]
        u.MonitorFromWindow.restype = wintypes.HANDLE
        u.MonitorFromPoint.argtypes = [wintypes.POINT, wintypes.DWORD]
        u.MonitorFromPoint.restype = wintypes.HANDLE
        u.GetMonitorInfoW.argtypes = [
            wintypes.HANDLE,
            ctypes.POINTER(MonitorInfoExW),
        ]
        u.GetMonitorInfoW.restype = wintypes.BOOL

    def find_window(self, pid):
        found = []
        if not pid:
            return None

        def callback(hwnd, _lparam):
            try:
                if not hwnd or not self.user32.IsWindowVisible(hwnd):
                    return True
                owner_pid = self.wt.DWORD()
                self.user32.GetWindowThreadProcessId(
                    hwnd, self.ctypes.byref(owner_pid)
                )
                if owner_pid.value != int(pid) or self.user32.GetWindow(hwnd, GW_OWNER):
                    return True
                class_name = self.ctypes.create_unicode_buffer(256)
                self.user32.GetClassNameW(hwnd, class_name, len(class_name))
                if class_name.value in CONSOLE_CLASSES:
                    return True
                size = self.client_size(hwnd)
                area = size[0] * size[1] if size else 0
                found.append((class_name.value == "UnrealWindow", area, int(hwnd)))
            except Exception:
                pass
            return True

        proc = self.WNDENUMPROC(callback)
        self.user32.EnumWindows(proc, 0)
        return max(found)[2] if found else None

    def wait_for_window(self, pid, timeout_s):
        deadline = time.monotonic() + max(0.0, float(timeout_s))
        while True:
            hwnd = self.find_window(pid)
            if hwnd or time.monotonic() >= deadline:
                return hwnd
            time.sleep(0.1)

    def client_size(self, hwnd):
        if not hwnd:
            return None
        rect = self.wt.RECT()
        if not self.user32.GetClientRect(hwnd, self.ctypes.byref(rect)):
            return None
        return _size((rect.right - rect.left, rect.bottom - rect.top))

    def monitor(self, hwnd):
        if hwnd:
            handle = self.user32.MonitorFromWindow(
                hwnd, MONITOR_DEFAULTTONEAREST
            )
        else:
            handle = self.user32.MonitorFromPoint(
                self.wt.POINT(0, 0), MONITOR_DEFAULTTOPRIMARY
            )
        info = self.MonitorInfoExW()
        info.cbSize = self.ctypes.sizeof(info)
        name = "unknown"
        if handle and self.user32.GetMonitorInfoW(handle, self.ctypes.byref(info)):
            name = info.szDevice
        return handle, name

    def dpi(self, hwnd, monitor):
        if hwnd:
            try:
                fn = self.user32.GetDpiForWindow
                fn.argtypes = [self.wt.HWND]
                fn.restype = self.wt.UINT
                value = int(fn(hwnd))
                if value:
                    return value
            except (AttributeError, OSError):
                pass
        if monitor and self.shcore is not None:
            try:
                x, y = self.wt.UINT(), self.wt.UINT()
                fn = self.shcore.GetDpiForMonitor
                fn.argtypes = [
                    self.wt.HANDLE,
                    self.ctypes.c_int,
                    self.ctypes.POINTER(self.wt.UINT),
                    self.ctypes.POINTER(self.wt.UINT),
                ]
                fn.restype = self.ctypes.c_long
                if fn(monitor, 0, self.ctypes.byref(x), self.ctypes.byref(y)) == 0:
                    return int(x.value)
            except (AttributeError, OSError):
                pass
        try:
            fn = self.user32.GetDpiForSystem
            fn.argtypes = []
            fn.restype = self.wt.UINT
            return int(fn()) or DEFAULT_DPI
        except (AttributeError, OSError):
            return DEFAULT_DPI


def capture_environment(
    pid=None,
    capture_size=None,
    viewport_size=None,
    wait_s=0.0,
    platform_name=None,
    backend=None,
):
    """Return awareness, capture/client/viewport sizes, DPI scale, and monitor."""
    platform_name = sys.platform if platform_name is None else platform_name
    awareness = make_dpi_aware(platform_name=platform_name)
    capture_size = _size(capture_size)
    viewport_size = _size(viewport_size)
    client_size = None
    hwnd = None
    dpi = DEFAULT_DPI
    monitor_name = "not-windows"

    if platform_name == "win32":
        backend = backend or WindowsCaptureBackend()
        hwnd = backend.wait_for_window(pid, wait_s)
        client_size = backend.client_size(hwnd)
        monitor, monitor_name = backend.monitor(hwnd)
        dpi = backend.dpi(hwnd, monitor)

    effective_capture = capture_size or viewport_size or client_size
    return {
        "awareness": awareness,
        "capture_size": list(effective_capture) if effective_capture else None,
        "client_size": list(client_size) if client_size else None,
        "viewport_size": list(viewport_size) if viewport_size else None,
        "dpi": int(dpi),
        "scale_percent": round(float(dpi) * 100.0 / DEFAULT_DPI, 1),
        "monitor": monitor_name,
        "hwnd": int(hwnd) if hwnd else None,
        "pid": int(pid) if pid else None,
    }


def format_environment(environment):
    scale = environment.get("scale_percent")
    scale_text = f"{scale:g}%" if isinstance(scale, (int, float)) else "unknown"
    return (
        f"awareness={environment.get('awareness')}; "
        f"capture={_size_text(environment.get('capture_size'))}; "
        f"client={_size_text(environment.get('client_size'))}; "
        f"viewport={_size_text(environment.get('viewport_size'))}; "
        f"{environment.get('dpi', DEFAULT_DPI)} DPI ({scale_text}); "
        f"monitor={environment.get('monitor') or 'unknown'}"
    )


def capture_preflight(
    capture_size,
    client_size=None,
    dpi=DEFAULT_DPI,
    monitor="unknown",
    minimum=MIN_CAPTURE_SIZE,
    awareness=None,
    viewport_size=None,
):
    """Require both known capture and client dimensions to meet the 1080p floor."""
    capture_size = _size(capture_size)
    client_size = _size(client_size)
    minimum = _size(minimum) or MIN_CAPTURE_SIZE
    environment = {
        "awareness": awareness,
        "capture_size": list(capture_size) if capture_size else None,
        "client_size": list(client_size) if client_size else None,
        "viewport_size": list(_size(viewport_size)) if _size(viewport_size) else None,
        "dpi": int(dpi or DEFAULT_DPI),
        "scale_percent": round(float(dpi or DEFAULT_DPI) * 100.0 / DEFAULT_DPI, 1),
        "monitor": monitor or "unknown",
        "minimum": list(minimum),
    }
    sizes = [size for size in (capture_size, client_size) if size is not None]
    too_small = [size for size in sizes if size[0] < minimum[0] or size[1] < minimum[1]]
    if capture_size is None or too_small:
        scale = environment["scale_percent"]
        raise CapturePreflightError(
            "Capture preflight FAIL: "
            f"capture {_size_text(capture_size)}, client {_size_text(client_size)}, "
            f"{environment['dpi']} DPI ({scale:g}%), monitor {environment['monitor']}; "
            f"requires at least {minimum[0]}x{minimum[1]}",
            environment,
        )
    environment["passed"] = True
    return environment


def capture_preflight_for_process(
    pid,
    capture_size=None,
    viewport_size=None,
    wait_s=10.0,
    log=print,
    backend=None,
):
    """Probe a live game process, log its metrics, and enforce the 1080p floor."""
    environment = capture_environment(
        pid=pid,
        capture_size=capture_size,
        viewport_size=viewport_size,
        wait_s=wait_s,
        backend=backend,
    )
    try:
        result = capture_preflight(
            capture_size=environment["capture_size"],
            client_size=environment["client_size"],
            dpi=environment["dpi"],
            monitor=environment["monitor"],
            awareness=environment["awareness"],
            viewport_size=environment["viewport_size"],
        )
    except CapturePreflightError as error:
        log(str(error))
        raise
    log("Capture preflight PASS: " + format_environment(result))
    return result


def log_environment_for_process(
    pid,
    capture_size=None,
    viewport_size=None,
    wait_s=2.0,
    log=print,
    backend=None,
):
    """Log playtest dimensions without applying the marketing 1080p floor."""
    environment = capture_environment(
        pid=pid,
        capture_size=capture_size,
        viewport_size=viewport_size,
        wait_s=wait_s,
        backend=backend,
    )
    log("DPI capture environment: " + format_environment(environment))
    return environment
