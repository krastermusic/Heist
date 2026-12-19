// Exercises simultaneous session restoration and rendering on one instance.
#include "../src/plugin.h"
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
  Plugin* p = new Plugin();
  p->init(false);
  if (argc > 1 && !p->loadPadFile(0, argv[1])) {
    std::fprintf(stderr, "Could not load test sample\n");
    p->destroy(); return 1;
  }
  Str saved = p->save();
  std::atomic<bool> start{false}, failed{false};
  std::atomic<int> blocks{0};
  std::atomic<int> writersDone{0};
  auto wait = [&] { while (!start.load(std::memory_order_acquire)) std::this_thread::yield(); };
  auto restore = [&] {
    wait();
    for (int i = 0; i < 12; ++i)
      if (!p->load(saved.c(), LOAD_SESSION)) failed.store(true);
    writersDone.fetch_add(1, std::memory_order_release);
  };
  std::thread a(restore), b(restore);
  std::thread audio([&] {
    float storage[64][256] = {};
    float* out[64];
    for (int i = 0; i < 64; ++i) out[i] = storage[i];
    wait();
    while (writersDone.load(std::memory_order_acquire) < 2 || blocks.load() < 2000) {
      p->hostProcess(nullptr, out, 64, 256);
      blocks.fetch_add(1);
    }
  });
  start.store(true, std::memory_order_release);
  a.join(); b.join(); audio.join();
  std::printf("Concurrent restores: 24; render calls: %d; %s\n", blocks.load(), failed.load() ? "FAIL" : "PASS");
  p->destroy();
  return failed.load() ? 1 : 0;
}
