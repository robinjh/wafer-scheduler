#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <iomanip>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>

struct Op {
  std::string p;
  int l, s, k, st, en, rq;
};
struct Lot {
  std::string p;
  int l, ar, fn;
};
struct Sum {
  std::string p;
  int ok, mk, ps;
  double mf;
};

int main() {
  constexpr int L = 12, S = 3, K = 2, H = 1000;
  int ar[L], du[L][S];
  for (int l = 0; l < L; ++l) {
    ar[l] = l * 3;
    for (int s = 0; s < S; ++s) du[l][s] = 7 + ((l * 5 + s * 4) % 8);
  }
  auto dn = [](int s, int k, int t) {
    return s == 1 && k == 0 && t >= 30 && t < 50;
  };

  std::vector<Op> ops;
  std::vector<Lot> lots;
  std::vector<Sum> sums;

  for (int md : {0, 1}) {
    std::string pn = md ? "SNO" : "FIFO";
    int nx[L]{}, rd[L]{}, fn[L], pr[L], tl[S][K], rm[S][K]{}, st[S][K]{};
    bool ac[L]{};
    for (int l = 0; l < L; ++l) {
      rd[l] = ar[l];
      fn[l] = -1;
      pr[l] = -1;
    }
    for (int s = 0; s < S; ++s)
      for (int k = 0; k < K; ++k) tl[s][k] = -1;

    int ps = 0;
    for (int t = 0; t < H; ++t) {
      for (int s = 0; s < S; ++s) {
        for (int k = 0; k < K; ++k) {
          if (tl[s][k] != -1 || dn(s, k, t)) continue;
          int b = -1;
          for (int l = 0; l < L; ++l) {
            if (ac[l] || nx[l] != s || rd[l] > t) continue;
            if (b < 0) {
              b = l;
            } else if (!md) {
              if (std::tie(rd[l], l) < std::tie(rd[b], b)) b = l;
            } else {
              if (std::tie(du[l][s], rd[l], l) < std::tie(du[b][s], rd[b], b))
                b = l;
            }
          }
          if (b >= 0) {
            assert(!ac[b] && nx[b] == s && pr[b] == s - 1);
            tl[s][k] = b;
            rm[s][k] = du[b][s];
            st[s][k] = t;
            ac[b] = true;
          }
        }
      }

      int cnt[L]{};
      for (int s = 0; s < S; ++s) {
        for (int k = 0; k < K; ++k) {
          int l = tl[s][k];
          if (l >= 0) {
            ++cnt[l];
            assert(cnt[l] <= 1 && nx[l] == s && pr[l] == s - 1);
            assert(st[s][k] < t || !dn(s, k, t));
          }
        }
      }

      for (int s = 0; s < S; ++s) {
        for (int k = 0; k < K; ++k) {
          int l = tl[s][k];
          if (l < 0) continue;
          if (dn(s, k, t)) {
            ++ps;
          } else if (--rm[s][k] == 0) {
            assert(ac[l] && nx[l] == s && pr[l] == s - 1);
            assert(t + 1 - st[s][k] >= du[l][s]);
            ops.push_back({pn, l, s, k, st[s][k], t + 1, du[l][s]});
            tl[s][k] = -1;
            ac[l] = false;
            pr[l] = s;
            ++nx[l];
            rd[l] = t + 1;
            if (nx[l] == S) fn[l] = t + 1;
          }
        }
      }
    }

    int ok = 0, mk = 0;
    double tf = 0;
    for (int l = 0; l < L; ++l) {
      lots.push_back({pn, l, ar[l], fn[l]});
      if (fn[l] >= 0) {
        assert(nx[l] == S && pr[l] == S - 1 && !ac[l]);
        ++ok;
        mk = std::max(mk, fn[l]);
        tf += fn[l] - ar[l];
      }
    }
    sums.push_back({pn, ok, mk, ps, ok ? tf / ok : 0.0});
  }

  std::cout << "policy,lot,stage,tool,start,end,required\n";
  for (const auto& o : ops)
    std::cout << o.p << ',' << o.l << ',' << o.s << ',' << o.k << ',' << o.st
              << ',' << o.en << ',' << o.rq << '\n';

  std::cout << "\npolicy,lot,arrival,completion,flow\n";
  for (const auto& x : lots)
    std::cout << x.p << ',' << x.l << ',' << x.ar << ',' << x.fn << ','
              << (x.fn >= 0 ? x.fn - x.ar : -1) << '\n';

  std::cout << "\npolicy,completed,makespan,mean_flow,paused_ticks\n"
            << std::fixed << std::setprecision(2);
  for (const auto& s : sums)
    std::cout << s.p << ',' << s.ok << ',' << s.mk << ',' << s.mf << ','
              << s.ps << '\n';
  return 0;
}
