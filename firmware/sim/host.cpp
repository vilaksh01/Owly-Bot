// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The emulator's host: runs the firmware's setup() and loop(), keeps the SD card in a folder, and serves
// the screen to a browser. The browser types into the device's own USB test console.
#include <Arduino.h>
#include <M5Unified.h>
#include <SD.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <signal.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "page.h"

void setup();
void loop();
extern uint32_t simLights[10];

SimSerial Serial;
SimEsp ESP;
SimCard SD;

#ifndef OWLY_FUZZ  // which has a clock of its own (fuzz/messages.cpp)
static const auto started = std::chrono::steady_clock::now();
uint32_t simMillis() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
}
void simDelay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
#endif
void SimEsp::restart() { exit(0); }

// ---- the console
static std::mutex gate;
static std::deque<char> typed;
void simType(const char* line) {
  std::lock_guard<std::mutex> held(gate);
  for (; *line; line++) typed.push_back(*line);
  typed.push_back('\n');
}
int SimSerial::available() {
  std::lock_guard<std::mutex> held(gate);
  return typed.size();
}
int SimSerial::read() {
  std::lock_guard<std::mutex> held(gate);
  if (typed.empty()) return -1;
  int c = (uint8_t)typed.front();
  typed.pop_front();
  return c;
}

// ---- the card
static std::string root = "sim-card";
void simCard(const char* folder) {
  root = folder;
  ::mkdir(folder, 0755);
  ::mkdir((root + "/owly").c_str(), 0755);
}
static std::string host(const std::string& p) { return root + p; }
struct SimFile {
  std::string path, full;
  FILE* f = nullptr;
  DIR* dir = nullptr;
  bool folder = false;
  ~SimFile() {
    if (f) fclose(f);
    if (dir) closedir(dir);
  }
};
static std::shared_ptr<SimFile> openAt(const std::string& path, const char* mode) {
  if (path.find("..") != std::string::npos) return nullptr;
  auto s = std::make_shared<SimFile>();
  s->path = path, s->full = host(path);
  struct stat st;
  if (!stat(s->full.c_str(), &st) && S_ISDIR(st.st_mode)) {
    s->folder = true, s->dir = opendir(s->full.c_str());
    return s->dir ? s : nullptr;
  }
  s->f = fopen(s->full.c_str(), mode[0] == 'w' ? "w+b" : mode[0] == 'a' ? "a+b" : "rb");
  return s->f ? s : nullptr;
}
File::operator bool() const { return (bool)f; }
size_t File::write(uint8_t c) { return write(&c, 1); }
size_t File::write(const uint8_t* d, size_t n) { return f && f->f ? fwrite(d, 1, n, f->f) : 0; }
int File::read() { return f && f->f ? fgetc(f->f) : -1; }
size_t File::read(uint8_t* d, size_t n) { return f && f->f ? fread(d, 1, n, f->f) : 0; }
int File::peek() {
  int c = read();
  if (c >= 0) ungetc(c, f->f);
  return c;
}
size_t File::size() const {
  struct stat st;
  return f && !stat(f->full.c_str(), &st) ? st.st_size : 0;
}
size_t File::position() const { return f && f->f ? ftell(f->f) : 0; }
bool File::seek(size_t at) { return f && f->f && !fseek(f->f, at, SEEK_SET); }
int File::available() { return f && f->f ? (int)(size() - position()) : 0; }
size_t File::readBytesUntil(char end, char* d, size_t n) {
  size_t i = 0;
  for (int c; i < n && (c = read()) >= 0 && c != end;) d[i++] = c;
  return i;
}
void File::flush() { if (f && f->f) fflush(f->f); }
void File::close() { f.reset(); }
bool File::isDirectory() const { return f && f->folder; }
File File::openNextFile() {
  if (!f || !f->dir) return File();
  while (dirent* e = readdir(f->dir))
    if (e->d_name[0] != '.') return File(openAt(f->path == "/" ? "/" + std::string(e->d_name) : f->path + "/" + e->d_name, "r"));
  return File();
}
void File::rewindDirectory() { if (f && f->dir) rewinddir(f->dir); }
const char* File::name() const { return f ? f->path.c_str() + f->path.rfind('/') + 1 : ""; }
const char* File::path() const { return f ? f->path.c_str() : ""; }
time_t File::getLastWrite() {
  struct stat st;
  return f && !stat(f->full.c_str(), &st) ? st.st_mtime : 0;
}
File SimCard::open(const String& path, const char* mode, bool) { return File(openAt(path.s, mode)); }
bool SimCard::exists(const String& p) { return !access(host(p.s).c_str(), F_OK); }
bool SimCard::mkdir(const String& p) { return !::mkdir(host(p.s).c_str(), 0755); }
bool SimCard::remove(const String& p) { return !::unlink(host(p.s).c_str()); }
bool SimCard::rmdir(const String& p) { return !::rmdir(host(p.s).c_str()); }
bool SimCard::rename(const String& a, const String& b) { return !::rename(host(a.s).c_str(), host(b.s).c_str()); }

#ifndef OWLY_FUZZ
// ---- the screen, copied after each turn of the firmware's loop
static std::vector<uint8_t> frame(320 * 240 * 2);
static void copyScreen() {
  static std::vector<lgfx::rgb565_t> pixels(320 * 240);
  M5.Display.readRect(0, 0, 320, 240, pixels.data());
  std::lock_guard<std::mutex> held(gate);
  memcpy(frame.data(), pixels.data(), frame.size());
}

// ---- the web page. It listens on this computer only.
static void answer(int to, const char* kind, const void* body, size_t n) {
  char head[160];
  int h = snprintf(head, sizeof(head), "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", kind, n);
  send(to, head, h, 0);
  for (size_t sent = 0; sent < n;) {
    ssize_t w = send(to, (const char*)body + sent, n - sent, 0);
    if (w <= 0) return;
    sent += w;
  }
}
// Headers and body may arrive apart: read until both are in, and no further than a console line needs.
static std::string request(int c) {
  timeval wait{2, 0};
  setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
  std::string q;
  char in[4096];
  while (q.size() < 16384) {
    ssize_t n = recv(c, in, sizeof(in), 0);
    if (n <= 0) break;
    q.append(in, n);
    size_t end = q.find("\r\n\r\n");
    if (end == std::string::npos) continue;
    size_t length = q.find("Content-Length: ");
    if (length == std::string::npos || q.size() >= end + 4 + strtoul(q.c_str() + length + 16, nullptr, 10)) break;
  }
  return q;
}
// M5Stack's case, for the page to draw in three dimensions. build.py says where it is.
static std::vector<char> caseMesh() {
  std::vector<char> out;
  const char* path = getenv("OWLY_SIM_CASE");
  if (FILE* f = path ? fopen(path, "rb") : nullptr) {
    char block[4096];
    for (size_t n; (n = fread(block, 1, sizeof(block), f)) > 0;) out.insert(out.end(), block, block + n);
    fclose(f);
  }
  return out;
}
static void serve(int port) {
  const std::vector<char> shell = caseMesh();
  int listener = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  sockaddr_in at{};
  at.sin_family = AF_INET, at.sin_port = htons(port), at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(listener, (sockaddr*)&at, sizeof(at)) || listen(listener, 8)) {
    fprintf(stderr, "port %d is taken: set OWLY_SIM_PORT\n", port);
    exit(1);
  }
  fprintf(stderr, "Owly emulator: http://127.0.0.1:%d\n", port);
  char expect[32];
  snprintf(expect, sizeof(expect), "127.0.0.1:%d", port);
  for (;;) {
    int c = accept(listener, nullptr, nullptr);
    if (c < 0) continue;
    std::string q = request(c);
    // Only this page may type into the console: another website in the same browser is refused.
    bool ours = q.find(std::string("Host: ") + expect) != std::string::npos || q.find("Host: localhost:") != std::string::npos;
    if (!ours) {
    } else if (q.rfind("GET / ", 0) == 0) {
      answer(c, "text/html; charset=utf-8", PAGE, strlen(PAGE));
    } else if (q.rfind("GET /case", 0) == 0) {
      answer(c, "application/octet-stream", shell.data(), shell.size());
    } else if (q.rfind("GET /frame", 0) == 0) {
      std::vector<uint8_t> body;
      {
        std::lock_guard<std::mutex> held(gate);
        body = frame;
        for (uint32_t light : simLights) body.insert(body.end(), {(uint8_t)(light >> 16), (uint8_t)(light >> 8), (uint8_t)light});
      }
      answer(c, "application/octet-stream", body.data(), body.size());
    } else if (q.rfind("POST /console", 0) == 0 && q.find("X-Owly: 1") != std::string::npos) {
      size_t body = q.find("\r\n\r\n");
      if (body != std::string::npos) {
        std::lock_guard<std::mutex> held(gate);
        for (char ch : q.substr(body + 4)) typed.push_back(ch);
        typed.push_back('\n');
      }
      answer(c, "text/plain", "ok", 2);
    }
    close(c);
  }
}

// As a computer does when it connects: the time, and how far from UTC it is.
static void setClock() {
  time_t now = time(nullptr);
  tm local;
  localtime_r(&now, &local);
  char line[64];
  snprintf(line, sizeof(line), "{\"time\":[%lld,%ld]}", (long long)now, local.tm_gmtoff);
  simType(line);
}

static int run(bool* running) {
  setup();
  setClock();
  while (*running) {
    loop();
    copyScreen();
  }
  return 0;
}

int main() {
  setenv("SDL_VIDEODRIVER", "dummy", 0);
  setenv("SDL_AUDIODRIVER", "dummy", 0);
  setenv("SDL_NO_SIGNAL_HANDLERS", "1", 0);  // or Ctrl+C is swallowed and it never stops
  signal(SIGPIPE, SIG_IGN);
  const char* card = getenv("OWLY_SIM_CARD");
  simCard(card ? card : "sim-card");
  const char* port = getenv("OWLY_SIM_PORT");
  std::thread(serve, port ? atoi(port) : 8765).detach();
  return lgfx::Panel_sdl::main(run, 16);
}
#endif
