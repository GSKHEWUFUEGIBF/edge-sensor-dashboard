"""
Edge Sensor Dashboard for our Arduino Nano 33 BLE Sense Rev2 demos.

This program reads the board over USB and shows dashboard.html in its own window.
The page is served only to this laptop and needs no internet. The board makes
every decision itself; the page only displays it.

Needs Python 3 and pyserial (pip install pyserial). Loading a demo also needs the
Arduino IDE. Only one program can use the USB port at a time, so close the Arduino
Serial Monitor first, and press "Release port" before uploading from the IDE.
"""
import csv
import ctypes
import glob
import hashlib
import json
import os
import queue
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import serial
from serial.tools import list_ports

ARDUINO_VID = 0x2341
BOARD_TYPE = "arduino:mbed_nano:nano33ble"
DEMOS = [f"D{n:02}" for n in range(1, 12)]
HERE = os.path.dirname(os.path.abspath(__file__))
RESULTS = os.path.join(HERE, "Results")
BUILDS = os.path.join(HERE, "Ready_Builds")
ADDRESS = ("127.0.0.1", 8733)               # this laptop only
TITLE = "Edge Sensor Dashboard"


def parse(line):
    """'D01,tilt_deg=3.2,state=UPRIGHT' -> demo, values, state, backup sensor"""
    parts = line.split(",")
    if parts[0] not in DEMOS:
        return None
    values, state, sensor = {}, None, None
    for part in parts[1:]:
        key, found, value = part.partition("=")
        if not found:
            return None
        if key == "state":
            state = value
        elif key == "sensor":
            sensor = value
        else:
            try:
                values[key] = float(value)
            except ValueError:
                return None
    return (parts[0], values, state, sensor) if state else None


def find_board():
    return next((p.device for p in list_ports.comports() if p.vid == ARDUINO_VID), None)


def arduino_cli(*arguments):
    """Run the command-line tool that comes with the Arduino IDE"""
    inside = os.path.join("Arduino IDE", "resources", "app", "lib", "backend", "resources",
                          "arduino-cli.exe")
    places = [os.path.join(os.environ.get("LOCALAPPDATA", ""), "Programs", inside),
              os.path.join(os.environ.get("PROGRAMFILES", ""), inside)]
    tool = shutil.which("arduino-cli") or next((p for p in places if os.path.exists(p)), None)
    if not tool:
        raise RuntimeError("Arduino IDE not found. Upload the sketch yourself.")
    done = subprocess.run([tool, *arguments], capture_output=True, text=True, errors="replace",
                          creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if done.returncode:
        reason = (done.stderr or done.stdout).strip().splitlines() or ["unknown error"]
        raise RuntimeError(reason[-1])


def ready_build(demo, tell):
    """Return the program file for a demo, compiling only if its code has changed.

    The file name holds a fingerprint of the source code, so an old build can
    never be loaded after the sketch is edited.
    """
    sketch = glob.glob(os.path.join(HERE, demo + "_*", demo + "_*.ino"))[0]
    with open(sketch, "rb") as file:
        mark = hashlib.sha256(file.read()).hexdigest()[:10]
    build = os.path.join(BUILDS, f"{demo}_{mark}.bin")
    if not os.path.exists(build):
        tell(f"Compiling demo {int(demo[1:])}. This can take 1 to 2 minutes...")
        with tempfile.TemporaryDirectory() as folder:
            arduino_cli("compile", "-b", BOARD_TYPE, "--output-dir", folder,
                        os.path.dirname(sketch))
            os.makedirs(BUILDS, exist_ok=True)
            for old in glob.glob(os.path.join(BUILDS, demo + "_*.bin")):
                os.remove(old)
            shutil.copy(os.path.join(folder, os.path.basename(sketch) + ".bin"), build)
    return build


class Board(threading.Thread):
    """Reads the serial port in the background and reconnects if it drops."""

    def __init__(self):
        super().__init__(daemon=True)
        self.lines = queue.Queue()
        self.status = "Looking for the board..."
        self.port = None
        self.released = False       # True = leave the port free for other programs
        self.loading = None         # demo being loaded, such as "D04"

    def tell(self, text):
        self.status = text

    def next_line(self):
        try:
            return self.lines.get_nowait()
        except queue.Empty:
            return None

    def load(self, demo):
        """Put a demo on the board without freezing the page"""
        if not self.loading:
            self.loading = demo
            threading.Thread(target=self.load_now, args=(demo,), daemon=True).start()

    def load_now(self, demo):
        self.released, problem = True, None
        try:
            build = ready_build(demo, self.tell)
            while self.port:        # wait until the reader has let go of the port
                time.sleep(0.05)
            self.tell(f"Loading demo {int(demo[1:])}...")
            try:
                self.upload(build)
            except RuntimeError:    # the port can vanish while the board restarts
                self.tell(f"Loading demo {int(demo[1:])} again...")
                self.upload(build)
        except (RuntimeError, OSError, IndexError) as error:
            problem = f"Demo {int(demo[1:])} was not loaded: {error}"
        while self.next_line() is not None:     # forget readings from the previous demo
            pass
        if problem:
            self.lines.put("LOAD FAILED: " + problem)
        self.released, self.loading = False, None

    def upload(self, build):
        for wait in range(16):      # up to 8 seconds for the board to come back
            name = find_board()
            if name:
                arduino_cli("upload", "-b", BOARD_TYPE, "-p", name, "--input-file", build)
                return
            time.sleep(0.5)
        raise RuntimeError("Board not found. Check the USB cable.")

    def run(self):
        while True:
            if self.released:
                if not self.loading:
                    self.status = "Port released. You can use the Arduino IDE now."
                time.sleep(0.1)
                continue
            name = find_board()
            if not name:
                self.status = "Board not found. Check the USB cable."
                time.sleep(1)
                continue
            try:
                with serial.Serial(name, 115200, timeout=0.2) as port:
                    self.port = port
                    if not self.released:
                        self.status = f"Connected on {name}"
                    received = b""
                    while not self.released:
                        received += port.read(port.in_waiting or 1)
                        *complete, received = received.split(b"\n")   # keep a half line
                        for line in complete:
                            text = line.decode("ascii", "ignore").strip()
                            if text:
                                self.lines.put(text)
            except (serial.SerialException, OSError) as error:
                busy = "PermissionError" in str(error)
                self.status = (f"{name} is busy. Close the Arduino Serial Monitor."
                               if busy else "Connection lost. Reconnecting...")
            self.port = None
            if not self.released:
                time.sleep(1)

    def send(self, text):
        try:
            if self.port:
                self.port.write(text.encode())
        except (serial.SerialException, OSError):
            pass


class Hub(threading.Thread):
    """Passes the board's readings to the page and keeps them for saving."""

    def __init__(self, board):
        super().__init__(daemon=True)
        self.board = board
        self.pages = set()          # one queue for each open page
        self.rows = []              # every reading of the present demo
        self.demo = self.error = self.saved = None
        self.last_page = time.time() + 20

    def status(self):
        return {"kind": "status", "text": self.board.status, "demo": self.demo,
                "connected": bool(self.board.port), "loading": self.board.loading,
                "released": self.board.released and not self.board.loading, "error": self.error}

    def publish(self, message):
        for page in list(self.pages):
            page.put(message)

    def load(self, demo):
        if not self.board.loading:
            self.rows, self.demo, self.error = [], None, None
            self.board.load(demo)

    def take(self, line):
        if line.startswith(("ERROR", "LOAD FAILED")):
            self.rows, self.demo, self.error = [], None, line
            return
        failed = (self.error or "").startswith("LOAD FAILED")
        reading = None if self.board.loading or failed else parse(line)
        if not reading:             # after a failed load the message stays on the screen
            return
        demo, values, state, sensor = reading
        if demo != self.demo:
            self.rows, self.demo, self.error = [], demo, None
        message = {"kind": "reading", "t": int(time.time() * 1000), "demo": demo,
                   "values": values, "state": state, "sensor": sensor}
        if state != "LEARNING":     # learning lines carry placeholder zeros
            self.rows.append(message)
        self.publish(message)

    def run(self):
        shown = None
        while True:
            while (line := self.board.next_line()) is not None:
                self.take(line)
            if self.status() != shown:
                shown = self.status()
                self.publish(shown)
            if self.pages:
                self.last_page = time.time()
            elif time.time() - self.last_page > 10 and not self.board.loading:
                os._exit(0)         # the window was closed, so free the USB port
            time.sleep(0.03)

    def save(self, automatic=False):
        """Save all readings as CSV and, if Pillow is installed, a screenshot"""
        rows, demo = list(self.rows), self.demo
        if not rows:
            return "Nothing to save yet"
        if automatic:
            if self.saved is self.rows:     # a second open page has already saved this run
                return "Saved readings"
            self.saved = self.rows
        os.makedirs(RESULTS, exist_ok=True)
        base = os.path.join(RESULTS, f"{demo}_{time.strftime('%Y%m%d_%H%M%S')}")
        keys = list(rows[0]["values"])
        with open(base + ".csv", "w", newline="") as file:
            writer = csv.writer(file)
            writer.writerow(["time_s"] + keys + ["state"])
            for row in rows:
                writer.writerow([f"{(row['t'] - rows[0]['t']) / 1000:.2f}"]
                                + [row["values"].get(key, "") for key in keys] + [row["state"]])
        try:
            pictured = save_picture(base + ".png")
        except (ImportError, OSError, AttributeError):
            pictured = False
        return "Saved readings and screenshot" if pictured else "Saved readings"


def find_window():
    """The dashboard window. Windows can keep a hidden helper window with the same title."""
    find = ctypes.windll.user32.FindWindowW
    find.restype = ctypes.c_void_p
    window = find("Chrome_WidgetWin_1", TITLE)      # the kind of window Edge and Chrome use
    return ctypes.c_void_p(window) if window else None


def save_picture(path):
    """Save a picture of the dashboard window. Returns False if it is not visible."""
    from PIL import Image
    user, gdi, pointer = ctypes.windll.user32, ctypes.windll.gdi32, ctypes.c_void_p
    user.GetWindowDC.restype = pointer
    gdi.CreateCompatibleDC.restype = gdi.CreateCompatibleBitmap.restype = pointer
    gdi.SelectObject.restype = pointer
    window = find_window()
    if not window or user.IsIconic(window):     # closed or minimised
        return False
    details, hidden = ctypes.windll.dwmapi.DwmGetWindowAttribute, (ctypes.c_long * 1)()
    details(window, 14, hidden, 4)
    if hidden[0]:                   # on another desktop, where the browser stops drawing it
        return False
    outer, inner = (ctypes.c_long * 4)(), (ctypes.c_long * 4)()
    user.GetWindowRect(window, outer)
    if details(window, 9, inner, 16):           # the visible frame, without the shadow
        inner = outer
    width, height = outer[2] - outer[0], outer[3] - outer[1]
    screen = pointer(user.GetWindowDC(window))
    memory = pointer(gdi.CreateCompatibleDC(screen))
    bitmap = pointer(gdi.CreateCompatibleBitmap(screen, width, height))
    gdi.SelectObject(memory, bitmap)
    user.PrintWindow(window, memory, 2)
    header = struct.pack("IiiHHIIiiII", 40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0) + bytes(16)
    pixels = ctypes.create_string_buffer(width * height * 4)
    gdi.GetDIBits(memory, bitmap, 0, height, pixels, ctypes.create_string_buffer(header), 0)
    gdi.DeleteDC(memory)
    gdi.DeleteObject(bitmap)
    user.ReleaseDC(window, screen)
    picture = Image.frombuffer("RGB", (width, height), pixels, "raw", "BGRX", 0, 1)
    picture = picture.crop((inner[0] - outer[0], inner[1] - outer[1],
                            inner[2] - outer[0], inner[3] - outer[1]))
    if not picture.getbbox():       # completely black: the screen is off
        return False
    picture.save(path)
    return True


class Page(BaseHTTPRequestHandler):
    """Serves the page, its live readings and its buttons."""
    hub = None

    def log_message(self, *arguments):
        pass                        # there is no console window to print to

    def answer(self, code, kind, body):
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/events":
            self.stream()
        elif self.path == "/":
            self.hub.last_page = time.time() + 20       # time for the page to connect
            with open(os.path.join(HERE, "dashboard.html"), "rb") as file:
                self.answer(200, "text/html; charset=utf-8", file.read())
        else:
            self.answer(404, "text/plain", b"Not found")

    def stream(self):
        """Keep one connection open and send each reading as it arrives"""
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        inbox = queue.Queue()
        self.hub.pages.add(inbox)
        try:
            earlier = [{**row, "old": True} for row in self.hub.rows[-300:]]
            for message in [self.hub.status()] + earlier:
                self.wfile.write(f"data: {json.dumps(message)}\n\n".encode())
            while True:
                try:
                    text = f"data: {json.dumps(inbox.get(timeout=1))}\n\n"
                except queue.Empty:
                    text = ": still here\n\n"
                self.wfile.write(text.encode())
                self.wfile.flush()
        except OSError:
            pass                    # the page was closed
        finally:
            self.hub.pages.discard(inbox)

    def do_POST(self):
        # Other websites cannot send this header, so they cannot press our buttons
        if self.headers.get("X-Dashboard") != "1":
            self.answer(403, "text/plain", b"Not allowed")
            return
        length = int(self.headers.get("Content-Length") or 0)
        data, reply = json.loads(self.rfile.read(length) or b"{}"), "ok"
        if self.path == "/load" and data.get("demo") in DEMOS:
            self.hub.load(data["demo"])
        elif self.path == "/send" and data.get("key") in tuple("nrygb"):
            self.hub.board.send(data["key"])
        elif self.path == "/release" and not self.hub.board.loading:
            self.hub.error, self.hub.board.released = None, bool(data.get("on"))
        elif self.path == "/save":
            reply = self.hub.save(bool(data.get("auto")))
        self.answer(200, "application/json", json.dumps(reply).encode())


class Server(ThreadingHTTPServer):
    allow_reuse_address = False     # so that a second copy is noticed

    def handle_error(self, *arguments):
        if not isinstance(sys.exc_info()[1], OSError):  # a page closed mid-answer is normal
            super().handle_error(*arguments)


def open_window(url):
    """Open the page in its own window, without tabs or an address bar"""
    folders = [os.environ.get(name, "") for name in ("PROGRAMFILES(X86)", "PROGRAMFILES", "LOCALAPPDATA")]
    programs = [r"Microsoft\Edge\Application\msedge.exe", r"Google\Chrome\Application\chrome.exe"]
    places = [os.path.join(folder, program) for program in programs for folder in folders]
    browser = next((place for place in places if os.path.isfile(place)), None)
    if not browser:
        webbrowser.open(url)
        return
    # its own folder, apart from the user's browser, and never signed in to an account
    profile = os.path.join(tempfile.gettempdir(), "edge_sensor_dashboard_window")
    subprocess.Popen([browser, f"--app={url}", f"--user-data-dir={profile}", "--start-maximized",
                      "--no-first-run", "--no-default-browser-check",
                      "--disable-features=msImplicitSignin", "--allow-browser-signin=false"])


def show_window():
    """Bring the open dashboard to the front. Returns False if there is none."""
    try:
        user, window = ctypes.windll.user32, find_window()
    except AttributeError:          # not Windows
        return False
    if window:
        user.ShowWindow(window, 9 if user.IsIconic(window) else 5)      # restore or show
        user.SetForegroundWindow(window)
    return bool(window)


def main(show=True):
    url = "http://%s:%d/" % ADDRESS
    try:
        server = Server(ADDRESS, Page)
    except OSError:                 # already running, so show that window instead
        if not show_window():
            urllib.request.urlopen(url, timeout=5).close()
            open_window(url)
        return
    board = Board()
    Page.hub = Hub(board)
    board.start()
    Page.hub.start()
    if show and not show_window():  # a page left open connects again by itself
        open_window(url)
    server.serve_forever()


if __name__ == "__main__":
    try:                            # correct screenshot size on scaled displays
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except (AttributeError, OSError):
        pass
    main()
