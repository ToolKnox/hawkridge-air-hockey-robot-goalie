// Host build of the goalie's web API for testing the page in a desktop browser (no board).
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
//
// Reads requests on stdin, one per line: "<path>\t<query>", answers each with one line "<code>\t<json>". Between
// requests the control step runs every SCAN_MS on the wall clock against a small simulated table: a carriage that
// moves at the commanded speed (no acceleration), the home switch at XC_HOME_TRIP and empty sensor rows.
// Extra paths for tests: "/host/puck" with query "row=a|b|none&x=<mm>" puts the puck over a row,
// "/host/beam" with query "side=robot|player&on=0|1" breaks or clears a goal beam. Started by serve_page.py.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

#include <string>

#include "goalie_logic.h"

static uint32_t ms() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

static bool arg(const std::string& q, const char* key, std::string& v) {
  std::string k = std::string(key) + "=";
  size_t p = 0;
  while (p <= q.size()) {
    size_t e = q.find('&', p);
    std::string kv = q.substr(p, e == std::string::npos ? std::string::npos : e - p);
    if (kv.compare(0, k.size(), k) == 0) { v = kv.substr(k.size()); return true; }
    if (e == std::string::npos) break;
    p = e + 1;
  }
  return false;
}

int main() {
  gk::Goalie g;
  gk::Inputs in;
  uint32_t now = ms();
  g.begin(now);
  double pos = 0, xTrue = 30;  // steps (logic frame), mm (real carriage)
  uint16_t seq = 0;
  int puckRow = -1;
  double puckX = 0;
  gk::Outputs out;
  std::string buf;
  for (;;) {
    uint32_t t = ms();
    while ((int32_t)(t - now) >= SCAN_MS) {
      now += SCAN_MS;
      if (out.setPosSeq != seq) { seq = out.setPosSeq; pos = out.setPos; }
      bool moving = false;
      if (out.en && out.mode == gk::M_MOVE) {
        double step = out.speedHz * SCAN_MS / 1000.0, d = out.target - pos;
        double m = fabs(d) <= step ? d : (d > 0 ? step : -step);
        pos += m;
        xTrue += m / STEPS_PER_MM;
        if (xTrue < -99.7) xTrue = -99.7;
        moving = fabs(m) > 0;
      }
      for (int r = 0; r < 2; r++)
        for (int k = 0; k < N_CH; k++) {
          double lvl = 50 + ((now / SCAN_MS) & 1 ? 2 : -2);
          if (puckRow == r) {
            double dx = (puckX - TC_X[k]) / 15.0;
            lvl += 400 * exp(-dx * dx);
          }
          in.amb[r][k] = 100;
          in.lit[r][k] = (uint16_t)(100 + lvl);
        }
      in.home = xTrue <= XC_HOME_TRIP;
      in.pos = (int32_t)lround(pos);
      in.running = moving || (out.en && out.mode == gk::M_MOVE && in.pos != out.target);
      out = g.tick(now, in);
      if (g.event()) { fprintf(stderr, "event %s\n", g.event()); g.clearEvent(); }
    }
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(0, &fds);
    timeval tv = {0, 1000};
    if (select(1, &fds, nullptr, nullptr, &tv) <= 0) continue;
    char c[512];
    ssize_t n = read(0, c, sizeof(c));
    if (n <= 0) return 0;
    buf.append(c, (size_t)n);
    size_t nl;
    while ((nl = buf.find('\n')) != std::string::npos) {
      std::string line = buf.substr(0, nl);
      buf.erase(0, nl + 1);
      size_t a = line.find('\t');
      std::string path = line.substr(0, a), query = a == std::string::npos ? "" : line.substr(a + 1);
      std::string v;
      if (path == "/host/puck") {
        puckRow = arg(query, "row", v) ? (v == "a" ? 0 : v == "b" ? 1 : -1) : -1;
        if (arg(query, "x", v)) puckX = atof(v.c_str());
        printf("200\t{\"ok\":true}\n");
      } else if (path == "/host/beam") {
        bool on = arg(query, "on", v) && v == "1";
        if (arg(query, "side", v)) (v == "robot" ? in.goalRobot : in.goalPlayer) = on;
        printf("200\t{\"ok\":true}\n");
      } else {
        int code = 200;
        const char* j = g.api(now, path.c_str(), query.c_str(), code);
        out = g.outputs();
        printf("%d\t%s\n", code, j);
      }
      fflush(stdout);
    }
  }
}
