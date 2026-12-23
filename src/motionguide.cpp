// Higgsfield Motion Guide
// Renders a gray-box previz from a .shots file, so a video model can follow
// your exact camera moves and cuts. One file, no libraries, CPU only.
//
// Build:  c++ -O2 -std=c++17 -pthread src/motionguide.cpp -o motionguide
// Use:    motionguide film.shots --plan            (print the shot table)
//         motionguide film.shots --frame 12 a.ppm  (one frame as an image)
//         motionguide film.shots | ffmpeg -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - guide.mp4

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

struct V3 { double x = 0, y = 0, z = 0; };
static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
static double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 unit(V3 a) { double l = std::sqrt(dot(a, a)); return l > 0 ? a * (1.0 / l) : a; }
static double mix(double a, double b, double t) { return a + (b - a) * t; }
static V3 mix(V3 a, V3 b, double t) { return {mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t)}; }
static const double PI = 3.14159265358979323846;

// A value that can change over one shot: "start -> end", or one constant value.
template <class T> struct Ramp { T a{}, b{}; bool set = false; T at(double t) const { return mix(a, b, t); } };

struct Thing {          // a gray stand-in for a product, a person or a set piece
  std::string name;
  bool ball = false;    // box or ball
  V3 pos;               // box: center of its bottom face. ball: center.
  V3 size{1, 1, 1};     // box: width, height, depth. ball: x = radius.
  double gray = 0.6, turn = 0;  // turn = degrees around the vertical axis
};

struct Shot {
  std::string name;
  double seconds = 2, startTime = 0;
  int firstFrame = 0, frames = 0;
  Ramp<double> lens;    // millimeters, full-frame
  Ramp<V3> cam, look;
  bool orbit = false;   // orbit: circle around look point
  Ramp<double> angle, radius, height;
  std::string ease = "inout";
  std::map<std::string, Ramp<V3>> moves;
  std::map<std::string, Ramp<double>> turns;
};

struct Film {
  int w = 1280, h = 720, fps = 24;
  double ground = 0.42, sky = 0.78;
  V3 sun = unit({-0.5, 0.8, 0.35});
  std::vector<Thing> things;
  std::vector<Shot> shots;
  int totalFrames = 0;
};

[[noreturn]] static void fail(const std::string& msg, int line = 0) {
  if (line) std::fprintf(stderr, "Line %d: %s\n", line, msg.c_str());
  else std::fprintf(stderr, "%s\n", msg.c_str());
  std::exit(1);
}

// Reads "a" or "a -> b" for numbers, or "x y z" / "x y z -> x y z" for points.
static std::vector<double> nums(std::vector<std::string>& t, size_t from, size_t n, bool& hasEnd, std::vector<double>& end, int line) {
  std::vector<double> a;
  size_t i = from;
  auto num = [&](size_t k) { if (k >= t.size()) fail("missing number", line); return std::atof(t[k].c_str()); };
  for (size_t k = 0; k < n; ++k) a.push_back(num(i++));
  hasEnd = i < t.size() && t[i] == "->";
  end = a;
  if (hasEnd) { ++i; for (size_t k = 0; k < n; ++k) end[k] = num(i++); }
  return a;
}
static Ramp<double> rampD(std::vector<std::string>& t, size_t from, int line) {
  bool e; std::vector<double> b; auto a = nums(t, from, 1, e, b, line);
  return {a[0], b[0], true};
}
static Ramp<V3> rampV(std::vector<std::string>& t, size_t from, int line) {
  bool e; std::vector<double> b; auto a = nums(t, from, 3, e, b, line);
  return {{a[0], a[1], a[2]}, {b[0], b[1], b[2]}, true};
}

static Film load(const std::string& path) {
  std::ifstream in(path);
  if (!in) fail("Can't open " + path);
  Film f;
  Shot* cur = nullptr;
  std::string raw;
  int line = 0;
  while (std::getline(in, raw)) {
    ++line;
    auto hash = raw.find('#');
    if (hash != std::string::npos) raw = raw.substr(0, hash);
    std::istringstream ss(raw);
    std::vector<std::string> t;
    for (std::string w; ss >> w;) t.push_back(w);
    if (t.empty()) continue;
    const std::string& k = t[0];
    if (k == "film") {
      if (t.size() < 4) fail("film needs: width height fps", line);
      f.w = std::atoi(t[1].c_str()); f.h = std::atoi(t[2].c_str()); f.fps = std::atoi(t[3].c_str());
    } else if (k == "ground") { f.ground = std::atof(t.at(1).c_str());
    } else if (k == "sky") { f.sky = std::atof(t.at(1).c_str());
    } else if (k == "sun") {   // sun <direction in degrees> <height in degrees>
      double az = std::atof(t.at(1).c_str()) * PI / 180, el = std::atof(t.at(2).c_str()) * PI / 180;
      f.sun = unit({std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)});
    } else if (k == "box" || k == "ball") {
      Thing th; th.name = t.at(1); th.ball = k == "ball";
      size_t need = th.ball ? 6 : 8;
      if (t.size() < need) fail(th.ball ? "ball needs: name x y z radius" : "box needs: name x y z width height depth", line);
      th.pos = {std::atof(t[2].c_str()), std::atof(t[3].c_str()), std::atof(t[4].c_str())};
      if (th.ball) { th.size.x = std::atof(t[5].c_str()); if (t.size() > 6) th.gray = std::atof(t[6].c_str()); }
      else {
        th.size = {std::atof(t[5].c_str()), std::atof(t[6].c_str()), std::atof(t[7].c_str())};
        if (t.size() > 8) th.gray = std::atof(t[8].c_str());
        if (t.size() > 9) th.turn = std::atof(t[9].c_str());
      }
      f.things.push_back(th);
    } else if (k == "shot") {  // shot <name> <seconds>
      if (t.size() < 3) fail("shot needs: name seconds", line);
      f.shots.push_back({});
      cur = &f.shots.back();
      cur->name = t[1]; cur->seconds = std::atof(t[2].c_str());
      cur->lens = {35, 35, true};
    } else {
      if (!cur) fail("'" + k + "' must come after a shot line", line);
      if (k == "lens") cur->lens = rampD(t, 1, line);
      else if (k == "cam") cur->cam = rampV(t, 1, line);
      else if (k == "look") cur->look = rampV(t, 1, line);
      else if (k == "orbit") cur->orbit = true, cur->angle = rampD(t, 1, line);
      else if (k == "radius") cur->radius = rampD(t, 1, line);
      else if (k == "height") cur->height = rampD(t, 1, line);
      else if (k == "ease") cur->ease = t.at(1);
      else if (k == "move") cur->moves[t.at(1)] = rampV(t, 2, line);
      else if (k == "turn") cur->turns[t.at(1)] = rampD(t, 2, line);
      else fail("unknown word '" + k + "'", line);
    }
  }
  if (f.shots.empty()) fail("No shots in " + path);
  double time = 0; int frame = 0;
  for (auto& s : f.shots) {
    if (!s.look.set) fail("shot '" + s.name + "' needs a look line");
    if (!s.orbit && !s.cam.set) fail("shot '" + s.name + "' needs a cam line or an orbit line");
    if (s.orbit && (!s.radius.set || !s.height.set)) fail("orbit shot '" + s.name + "' needs radius and height lines");
    s.startTime = time; s.firstFrame = frame;
    s.frames = std::max(1, (int)std::lround(s.seconds * f.fps));  // cuts always land on whole frames
    time += s.frames / (double)f.fps; frame += s.frames;
    for (auto& m : s.moves) if (std::none_of(f.things.begin(), f.things.end(), [&](const Thing& th) { return th.name == m.first; })) fail("move: no object called '" + m.first + "'");
    for (auto& m : s.turns) if (std::none_of(f.things.begin(), f.things.end(), [&](const Thing& th) { return th.name == m.first; })) fail("turn: no object called '" + m.first + "'");
  }
  f.totalFrames = frame;
  return f;
}

static double eased(const std::string& e, double t) {
  if (e == "linear") return t;
  if (e == "in") return t * t;
  if (e == "out") return 1 - (1 - t) * (1 - t);
  return t * t * (3 - 2 * t);  // inout
}

struct View { V3 eye, fwd, right, up; double tanHalf; std::vector<Thing> things; };

static View viewAt(const Film& f, int frame) {
  const Shot* s = &f.shots.back();
  for (auto& sh : f.shots) if (frame < sh.firstFrame + sh.frames) { s = &sh; break; }
  double raw = s->frames > 1 ? (frame - s->firstFrame) / double(s->frames - 1) : 0;
  double t = eased(s->ease, std::clamp(raw, 0.0, 1.0));
  View v;
  V3 target = s->look.at(t);
  if (s->orbit) {
    double a = s->angle.at(t) * PI / 180, r = s->radius.at(t);
    v.eye = {target.x + std::sin(a) * r, s->height.at(t), target.z + std::cos(a) * r};
  } else v.eye = s->cam.at(t);
  v.fwd = unit(target - v.eye);
  v.right = unit(cross(v.fwd, {0, 1, 0}));
  v.up = cross(v.right, v.fwd);
  v.tanHalf = 12.0 / s->lens.at(t);  // 24 mm tall sensor
  v.things = f.things;
  for (auto& th : v.things) {
    auto m = s->moves.find(th.name); if (m != s->moves.end()) th.pos = m->second.at(t);
    auto r = s->turns.find(th.name); if (r != s->turns.end()) th.turn = r->second.at(t);
  }
  return v;
}

// Ray hits: distance, normal, gray value. Returns false on miss.
static bool hitThing(const Thing& th, V3 o, V3 d, double& dist, V3& n) {
  if (th.ball) {
    V3 oc = o - th.pos; double r = th.size.x;
    double b = dot(oc, d), c = dot(oc, oc) - r * r, disc = b * b - c;
    if (disc < 0) return false;
    double q = -b - std::sqrt(disc);
    if (q < 1e-4) return false;
    dist = q; n = unit((o + d * q) - th.pos); return true;
  }
  // box: move the ray into the box's own space (turned around Y)
  double a = -th.turn * PI / 180, ca = std::cos(a), sa = std::sin(a);
  auto rot = [&](V3 p) { return V3{p.x * ca + p.z * sa, p.y, -p.x * sa + p.z * ca}; };
  V3 lo = rot(o - V3{th.pos.x, th.pos.y + th.size.y / 2, th.pos.z}), ld = rot(d);
  V3 half = th.size * 0.5;
  double tmin = -1e30, tmax = 1e30; int axis = 0; double sign = 1;
  double oa[3] = {lo.x, lo.y, lo.z}, da[3] = {ld.x, ld.y, ld.z}, ha[3] = {half.x, half.y, half.z};
  for (int i = 0; i < 3; ++i) {
    if (std::fabs(da[i]) < 1e-12) { if (std::fabs(oa[i]) > ha[i]) return false; continue; }
    double t1 = (-ha[i] - oa[i]) / da[i], t2 = (ha[i] - oa[i]) / da[i];
    double s1 = -1;
    if (t1 > t2) std::swap(t1, t2), s1 = 1;
    if (t1 > tmin) tmin = t1, axis = i, sign = s1;
    tmax = std::min(tmax, t2);
    if (tmin > tmax) return false;
  }
  if (tmin < 1e-4) return false;
  dist = tmin;
  V3 ln{0, 0, 0}; (axis == 0 ? ln.x : axis == 1 ? ln.y : ln.z) = sign;
  n = V3{ln.x * ca - ln.z * sa, ln.y, ln.x * sa + ln.z * ca};  // back to world space
  return true;
}

static bool firstHit(const View& v, V3 o, V3 d, double& dist, V3& n, double& gray, bool& isGround) {
  dist = 1e30; isGround = false; bool any = false;
  if (d.y < -1e-9) { double t = -o.y / d.y; if (t > 1e-4) { dist = t; n = {0, 1, 0}; isGround = true; any = true; } }
  for (auto& th : v.things) {
    double t; V3 nn;
    if (hitThing(th, o, d, t, nn) && t < dist) { dist = t; n = nn; gray = th.gray; isGround = false; any = true; }
  }
  return any;
}

static unsigned char toByte(double c) { c = std::pow(std::clamp(c, 0.0, 1.0), 1 / 2.2); return (unsigned char)std::lround(c * 255); }

static void renderFrame(const Film& f, int frame, std::vector<unsigned char>& rgb) {
  View v = viewAt(f, frame);
  rgb.assign((size_t)f.w * f.h * 3, 0);
  double aspect = f.w / double(f.h);
  auto rows = [&](int y0, int y1) {
    for (int y = y0; y < y1; ++y)
      for (int x = 0; x < f.w; ++x) {
        double px = ((x + 0.5) / f.w * 2 - 1) * v.tanHalf * aspect, py = (1 - (y + 0.5) / f.h * 2) * v.tanHalf;
        V3 d = unit(v.fwd + v.right * px + v.up * py);
        double dist, gray = 0; V3 n; bool ground;
        double c;
        if (!firstHit(v, v.eye, d, dist, n, gray, ground)) {
          c = mix(f.sky, f.sky * 0.7, std::max(0.0, d.y));  // plain sky, a little darker up high
        } else {
          V3 p = v.eye + d * dist;
          if (ground) {  // 1 m checker floor, so every camera move reads clearly
            bool odd = ((int)std::floor(p.x) + (int)std::floor(p.z)) & 1;
            gray = f.ground + (odd ? 0.05 : -0.05);
          }
          double sunLight = std::max(0.0, dot(n, f.sun));
          double sd; V3 sn; double sg; bool sgnd;
          if (sunLight > 0 && firstHit(v, p + n * 1e-3, f.sun, sd, sn, sg, sgnd) && !sgnd) sunLight = 0;  // shadow
          c = gray * (0.32 + 0.68 * sunLight);
          double fog = 1 - std::exp(-dist * 0.012);
          c = mix(c, f.sky, fog);
        }
        unsigned char b = toByte(c);
        size_t i = ((size_t)y * f.w + x) * 3;
        rgb[i] = rgb[i + 1] = rgb[i + 2] = b;
      }
  };
  unsigned n = std::max(1u, std::thread::hardware_concurrency());
  std::vector<std::thread> pool;
  for (unsigned i = 0; i < n; ++i) pool.emplace_back(rows, (int)(f.h * i / n), (int)(f.h * (i + 1) / n));
  for (auto& t : pool) t.join();
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "Usage: motionguide film.shots [--plan | --frame N out.ppm]\n");
    return 1;
  }
  Film f = load(argv[1]);
  std::string mode = argc > 2 ? argv[2] : "";
  if (mode == "--plan") {
    std::printf("%-14s %8s %8s %7s %7s\n", "shot", "start", "end", "frames", "middle");
    for (auto& s : f.shots)
      std::printf("%-14s %8.3f %8.3f %7d %7.3f\n", s.name.c_str(), s.startTime, s.startTime + s.frames / (double)f.fps,
                  s.frames, s.startTime + s.frames / (2.0 * f.fps));
    std::printf("total: %.3f s, %d frames at %d fps, %dx%d\n", f.totalFrames / (double)f.fps, f.totalFrames, f.fps, f.w, f.h);
    return 0;
  }
  std::vector<unsigned char> rgb;
  if (mode == "--frame") {
    if (argc < 5) fail("Usage: motionguide film.shots --frame N out.ppm");
    renderFrame(f, std::clamp(std::atoi(argv[3]), 0, f.totalFrames - 1), rgb);
    FILE* out = std::fopen(argv[4], "wb");
    if (!out) fail("Can't write " + std::string(argv[4]));
    std::fprintf(out, "P6\n%d %d\n255\n", f.w, f.h);
    std::fwrite(rgb.data(), 1, rgb.size(), out);
    std::fclose(out);
    return 0;
  }
#ifdef _WIN32
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  for (int i = 0; i < f.totalFrames; ++i) {
    renderFrame(f, i, rgb);
    std::fwrite(rgb.data(), 1, rgb.size(), stdout);
    if (i % f.fps == 0) std::fprintf(stderr, "\rframe %d / %d", i, f.totalFrames);
  }
  std::fprintf(stderr, "\rdone: %d frames            \n", f.totalFrames);
  return 0;
}
