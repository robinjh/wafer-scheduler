#include <algorithm>
#include <array>
#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

struct LotSpec {
  int id, arr, due;
  std::array<int, 3> dur;
};

struct OpRec {
  int lot, st, tl, start, end, req;
};

struct Tool {
  int lot = -1, rem = 0, start = 0;
};

struct LotState {
  int next_st = 0, last_st = -1, ready = 0, comp = -1;
  bool active = false;
};

static bool parse_u64(const char* s, uint64_t& out) {
  if (!s || *s < '0' || *s > '9') return false;
  errno = 0;
  char* end = nullptr;
  unsigned long long v = std::strtoull(s, &end, 10);
  if (errno == ERANGE || end == s || *end != '\0') return false;
  out = static_cast<uint64_t>(v);
  return true;
}

static bool parse_range(const char* s, uint64_t lo, uint64_t hi, int& out) {
  uint64_t v = 0;
  if (!parse_u64(s, v) || v < lo || v > hi) return false;
  out = static_cast<int>(v);
  return true;
}

static std::vector<LotSpec> gen_workload(uint32_t seed, int n, int gap) {
  std::mt19937 rng(seed);
  auto ri = [&](int lo, int hi) {
    return lo + static_cast<int>(rng() % static_cast<uint32_t>(hi - lo + 1));
  };
  std::vector<LotSpec> lots;
  lots.reserve(n);
  int cur_arr = 0;
  for (int i = 0; i < n; ++i) {
    if (i > 0) cur_arr += ri(1, gap);
    std::array<int, 3> d{ri(4, 20), ri(4, 20), ri(4, 20)};
    int sum_d = d[0] + d[1] + d[2];
    lots.push_back({i, cur_arr, cur_arr + sum_d + ri(5, 30), d});
  }
  return lots;
}

enum class Policy { FCFS, SPT, EDD };

static const char* policy_name(Policy p) {
  return p == Policy::FCFS ? "FCFS" : (p == Policy::SPT ? "SPT" : "EDD");
}

static void run_sim(Policy pol, const std::vector<LotSpec>& spec, int bd_start, int bd_dur) {
  const int n = static_cast<int>(spec.size());
  std::vector<LotState> st(n);
  int sum_all = 0, max_arr = 0;
  for (int i = 0; i < n; ++i) {
    st[i].ready = spec[i].arr;
    max_arr = std::max(max_arr, spec[i].arr);
    sum_all += spec[i].dur[0] + spec[i].dur[1] + spec[i].dur[2];
  }
  const int horizon = max_arr + sum_all + bd_dur + 1000;
  std::array<std::array<Tool, 2>, 3> tools{};
  std::vector<OpRec> ops;
  ops.reserve(n * 3);
  int completed = 0, paused_ticks = 0;

  auto is_down = [&](int s, int k, int t) {
    return s == 1 && k == 0 && bd_dur > 0 && t >= bd_start && t < bd_start + bd_dur;
  };

  auto better = [&](int a, int b, int s) {
    if (pol == Policy::FCFS) {
      if (st[a].ready != st[b].ready) return st[a].ready < st[b].ready;
      if (spec[a].arr != spec[b].arr) return spec[a].arr < spec[b].arr;
      return a < b;
    }
    if (pol == Policy::SPT) {
      if (spec[a].dur[s] != spec[b].dur[s]) return spec[a].dur[s] < spec[b].dur[s];
      if (st[a].ready != st[b].ready) return st[a].ready < st[b].ready;
      return a < b;
    }
    if (spec[a].due != spec[b].due) return spec[a].due < spec[b].due;
    if (st[a].ready != st[b].ready) return st[a].ready < st[b].ready;
    return a < b;
  };

  for (int t = 0; t < horizon && completed < n; ++t) {
    for (int s = 0; s < 3; ++s) {
      for (int k = 0; k < 2; ++k) {
        Tool& tl = tools[s][k];
        if (tl.lot != -1 || is_down(s, k, t)) continue;
        int pick = -1;
        for (int i = 0; i < n; ++i) {
          if (!st[i].active && st[i].next_st == s && st[i].ready <= t) {
            if (pick == -1 || better(i, pick, s)) pick = i;
          }
        }
        if (pick != -1) {
          assert(st[pick].last_st == s - 1);
          tl.lot = pick;
          tl.rem = spec[pick].dur[s];
          tl.start = t;
          st[pick].active = true;
        }
      }
    }

    std::vector<int> owned(n, 0);
    for (int s = 0; s < 3; ++s) {
      for (int k = 0; k < 2; ++k) {
        int id = tools[s][k].lot;
        if (id != -1) {
          ++owned[id];
          assert(owned[id] == 1);
          assert(st[id].active && st[id].next_st == s && st[id].last_st == s - 1);
        }
      }
    }
    for (int i = 0; i < n; ++i) assert(owned[i] == (st[i].active ? 1 : 0));

    for (int s = 0; s < 3; ++s) {
      for (int k = 0; k < 2; ++k) {
        Tool& tl = tools[s][k];
        if (tl.lot == -1) continue;
        if (is_down(s, k, t)) {
          ++paused_ticks;
          continue;
        }
        if (--tl.rem == 0) {
          int id = tl.lot, end_t = t + 1;
          assert(end_t - tl.start >= spec[id].dur[s]);
          ops.push_back({id, s, k, tl.start, end_t, spec[id].dur[s]});
          st[id].active = false;
          st[id].last_st = s;
          st[id].next_st = s + 1;
          st[id].ready = end_t;
          if (st[id].next_st == 3) {
            st[id].comp = end_t;
            ++completed;
          }
          tl.lot = -1;
        }
      }
    }
  }

  const char* pn = policy_name(pol);
  for (const auto& op : ops) {
    std::cout << "OP," << pn << ',' << op.lot << ',' << op.st << ',' << op.tl << ','
              << op.start << ',' << op.end << ',' << op.req << '\n';
  }
  int makespan = 0, late = 0;
  long long flow_sum = 0, tard_sum = 0;
  for (int i = 0; i < n; ++i) {
    std::cout << "LOT," << pn << ',' << i << ',' << spec[i].arr << ','
              << st[i].comp << ',' << spec[i].due << '\n';
    if (st[i].comp >= 0) {
      makespan = std::max(makespan, st[i].comp);
      flow_sum += (st[i].comp - spec[i].arr);
      int tard = std::max(0, st[i].comp - spec[i].due);
      tard_sum += tard;
      if (tard > 0) ++late;
    }
  }
  double mf = completed ? static_cast<double>(flow_sum) / completed : 0.0;
  double mt = completed ? static_cast<double>(tard_sum) / completed : 0.0;
  std::cout << "SUMMARY," << pn << ',' << completed << ',' << makespan << ','
            << std::fixed << std::setprecision(2) << mf << ',' << mt << ','
            << late << ',' << paused_ticks << '\n';
}

int main(int argc, char** argv) {
  if (argc != 6) {
    std::cerr << "Usage: sim <seed:uint> <n:1..100> <gap:1..30> <bd_start:0..500> <bd_dur:0..200>\n";
    return 1;
  }
  uint64_t seed64 = 0;
  int n = 0, gap = 0, bd_start = 0, bd_dur = 0;
  if (!parse_u64(argv[1], seed64) || seed64 > std::numeric_limits<uint32_t>::max() ||
      !parse_range(argv[2], 1, 100, n) || !parse_range(argv[3], 1, 30, gap) ||
      !parse_range(argv[4], 0, 500, bd_start) || !parse_range(argv[5], 0, 200, bd_dur)) {
    std::cerr << "Invalid arguments\n";
    return 1;
  }
  auto workload = gen_workload(static_cast<uint32_t>(seed64), n, gap);
  run_sim(Policy::FCFS, workload, bd_start, bd_dur);
  run_sim(Policy::SPT, workload, bd_start, bd_dur);
  run_sim(Policy::EDD, workload, bd_start, bd_dur);
  return 0;
}
