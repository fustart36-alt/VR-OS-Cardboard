// Motor de ajedrez de VR OS: reglas completas y bot con 3 niveles. Solo cabecera.
#ifndef VROS_CHESS_ENGINE_H_
#define VROS_CHESS_ENGINE_H_
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace vros {
namespace chess {

enum { kEmpty = 0, kPawn = 1, kKnight = 2, kBishop = 3, kRook = 4, kQueen = 5, kKing = 6 };
enum { kFlagCapture = 1, kFlagEp = 2, kFlagCastle = 4, kFlagDouble = 8 };
enum Status { kOngoing = 0, kCheckmate, kStalemate, kDrawFifty, kDrawMaterial };

struct Move {
  uint8_t from = 0, to = 0, promo = 0, flags = 0;
};
struct MoveList {
  Move m[256];
  int n = 0;
  void Add(int f, int t, int promo, int flags) {
    m[n].from = f; m[n].to = t; m[n].promo = promo; m[n].flags = flags; ++n;
  }
};
struct State {
  int8_t sq[64];
  int side = 0;      // 0 blancas, 1 negras
  int castle = 0;    // 1 blancas corto, 2 blancas largo, 4 negras corto, 8 negras largo
  int ep = -1;
  int halfmove = 0;
  int fullmove = 1;
};

inline bool SetFen(State* s, const char* fen) {
  std::memset(s->sq, 0, sizeof(s->sq));
  int r = 7, f = 0;
  const char* p = fen;
  for (; *p && *p != ' '; ++p) {
    char c = *p;
    if (c == '/') { --r; f = 0; continue; }
    if (c >= '1' && c <= '8') { f += c - '0'; continue; }
    int t = 0;
    switch (c | 32) {
      case 'p': t = kPawn; break; case 'n': t = kKnight; break; case 'b': t = kBishop; break;
      case 'r': t = kRook; break; case 'q': t = kQueen; break; case 'k': t = kKing; break;
      default: return false;
    }
    if (r < 0 || f > 7) return false;
    s->sq[r * 8 + f] = (int8_t)(t | ((c >= 'a') ? 8 : 0));
    ++f;
  }
  if (*p == ' ') ++p;
  s->side = (*p == 'b') ? 1 : 0;
  while (*p && *p != ' ') ++p;
  if (*p == ' ') ++p;
  s->castle = 0;
  for (; *p && *p != ' '; ++p) {
    if (*p == 'K') s->castle |= 1; else if (*p == 'Q') s->castle |= 2;
    else if (*p == 'k') s->castle |= 4; else if (*p == 'q') s->castle |= 8;
  }
  if (*p == ' ') ++p;
  s->ep = -1;
  if (*p >= 'a' && *p <= 'h' && p[1] >= '1' && p[1] <= '8') s->ep = (p[1] - '1') * 8 + (*p - 'a');
  while (*p && *p != ' ') ++p;
  s->halfmove = (*p == ' ') ? std::atoi(p + 1) : 0;
  s->fullmove = 1;
  return true;
}
inline void SetStart(State* s) {
  SetFen(s, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

inline bool Attacked(const State& s, int target, int by) {
  const int tr = target >> 3, tf = target & 7;
  const int pawn = kPawn | (by ? 8 : 0);
  const int pr = by == 0 ? tr - 1 : tr + 1;
  if (pr >= 0 && pr < 8) {
    if (tf > 0 && s.sq[pr * 8 + tf - 1] == pawn) return true;
    if (tf < 7 && s.sq[pr * 8 + tf + 1] == pawn) return true;
  }
  static const int kn[8][2] = {{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
  const int knight = kKnight | (by ? 8 : 0), king = kKing | (by ? 8 : 0);
  for (const auto& d : kn) {
    int r = tr + d[0], f = tf + d[1];
    if (r >= 0 && r < 8 && f >= 0 && f < 8 && s.sq[r * 8 + f] == knight) return true;
  }
  for (int dr = -1; dr <= 1; ++dr)
    for (int df = -1; df <= 1; ++df) {
      if (!dr && !df) continue;
      int r = tr + dr, f = tf + df;
      if (r >= 0 && r < 8 && f >= 0 && f < 8 && s.sq[r * 8 + f] == king) return true;
      // deslizantes en esta direccion
      r = tr + dr; f = tf + df;
      while (r >= 0 && r < 8 && f >= 0 && f < 8) {
        int p = s.sq[r * 8 + f];
        if (p) {
          if ((p >> 3) == by) {
            int t = p & 7;
            bool diag = dr && df;
            if (t == kQueen || (diag && t == kBishop) || (!diag && t == kRook)) return true;
          }
          break;
        }
        r += dr; f += df;
      }
    }
  return false;
}
inline int FindKing(const State& s, int side) {
  const int k = kKing | (side ? 8 : 0);
  for (int i = 0; i < 64; ++i) if (s.sq[i] == k) return i;
  return -1;
}
inline bool InCheck(const State& s, int side) {
  int k = FindKing(s, side);
  return k >= 0 && Attacked(s, k, side ^ 1);
}

inline void GenPseudo(const State& s, MoveList* out, bool only_captures = false) {
  const int me = s.side, enemy = me ^ 1;
  for (int from = 0; from < 64; ++from) {
    int p = s.sq[from];
    if (!p || (p >> 3) != me) continue;
    int type = p & 7, r = from >> 3, f = from & 7;
    if (type == kPawn) {
      int dir = me ? -1 : 1, start = me ? 6 : 1, last = me ? 0 : 7;
      int nr = r + dir;
      if (nr < 0 || nr > 7) continue;
      auto add = [&](int to, int flags) {
        if ((to >> 3) == last) {
          for (int pr : {kQueen, kRook, kBishop, kKnight}) out->Add(from, to, pr, flags);
        } else out->Add(from, to, 0, flags);
      };
      if (!only_captures && !s.sq[nr * 8 + f]) {
        add(nr * 8 + f, 0);
        if (r == start && !s.sq[(r + 2 * dir) * 8 + f]) out->Add(from, (r + 2 * dir) * 8 + f, 0, kFlagDouble);
      }
      for (int df = -1; df <= 1; df += 2) {
        int nf = f + df;
        if (nf < 0 || nf > 7) continue;
        int to = nr * 8 + nf, q = s.sq[to];
        if (q && (q >> 3) == enemy) add(to, kFlagCapture);
        else if (!q && to == s.ep) out->Add(from, to, 0, kFlagCapture | kFlagEp);
      }
    } else if (type == kKnight || type == kKing) {
      static const int kn[8][2] = {{1,2},{2,1},{-1,2},{-2,1},{1,-2},{2,-1},{-1,-2},{-2,-1}};
      static const int kg[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
      const int(*d)[2] = (type == kKnight) ? kn : kg;
      for (int i = 0; i < 8; ++i) {
        int nr = r + d[i][0], nf = f + d[i][1];
        if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
        int to = nr * 8 + nf, q = s.sq[to];
        if (!q) { if (!only_captures) out->Add(from, to, 0, 0); }
        else if ((q >> 3) == enemy) out->Add(from, to, 0, kFlagCapture);
      }
      if (type == kKing && !only_captures) {
        int base = me ? 56 : 0;
        if (from == base + 4 && !Attacked(s, from, enemy)) {
          if ((s.castle & (me ? 4 : 1)) && !s.sq[base + 5] && !s.sq[base + 6] && s.sq[base + 7] == (kRook | (me ? 8 : 0)) &&
              !Attacked(s, base + 5, enemy) && !Attacked(s, base + 6, enemy))
            out->Add(from, base + 6, 0, kFlagCastle);
          if ((s.castle & (me ? 8 : 2)) && !s.sq[base + 3] && !s.sq[base + 2] && !s.sq[base + 1] &&
              s.sq[base] == (kRook | (me ? 8 : 0)) && !Attacked(s, base + 3, enemy) && !Attacked(s, base + 2, enemy))
            out->Add(from, base + 2, 0, kFlagCastle);
        }
      }
    } else {
      static const int dd[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
      int from_i = (type == kBishop) ? 4 : 0, to_i = (type == kRook) ? 4 : 8;
      for (int i = from_i; i < to_i; ++i) {
        int nr = r + dd[i][0], nf = f + dd[i][1];
        while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
          int to = nr * 8 + nf, q = s.sq[to];
          if (!q) { if (!only_captures) out->Add(from, to, 0, 0); }
          else { if ((q >> 3) == enemy) out->Add(from, to, 0, kFlagCapture); break; }
          nr += dd[i][0]; nf += dd[i][1];
        }
      }
    }
  }
}

inline void Apply(State& s, const Move& m) {
  const int p = s.sq[m.from], type = p & 7, black = (p >> 3) & 1;
  const bool capture = s.sq[m.to] != 0 || (m.flags & kFlagEp);
  s.halfmove = (type == kPawn || capture) ? 0 : s.halfmove + 1;
  s.sq[m.to] = (int8_t)p;
  s.sq[m.from] = 0;
  if (m.flags & kFlagEp) s.sq[black ? m.to + 8 : m.to - 8] = 0;
  if (m.promo) s.sq[m.to] = (int8_t)(m.promo | (black ? 8 : 0));
  if (m.flags & kFlagCastle) {
    if (m.to == 6) { s.sq[5] = s.sq[7]; s.sq[7] = 0; }
    else if (m.to == 2) { s.sq[3] = s.sq[0]; s.sq[0] = 0; }
    else if (m.to == 62) { s.sq[61] = s.sq[63]; s.sq[63] = 0; }
    else { s.sq[59] = s.sq[56]; s.sq[56] = 0; }
  }
  s.ep = (m.flags & kFlagDouble) ? (m.from + m.to) / 2 : -1;
  if (type == kKing) s.castle &= black ? ~12 : ~3;
  if (m.from == 0 || m.to == 0) s.castle &= ~2;
  if (m.from == 7 || m.to == 7) s.castle &= ~1;
  if (m.from == 56 || m.to == 56) s.castle &= ~8;
  if (m.from == 63 || m.to == 63) s.castle &= ~4;
  if (black) ++s.fullmove;
  s.side ^= 1;
}

// Jugadas legales del bando que mueve.
inline void GenLegal(const State& s, MoveList* out) {
  MoveList ps;
  GenPseudo(s, &ps);
  for (int i = 0; i < ps.n; ++i) {
    State c = s;
    Apply(c, ps.m[i]);
    if (!InCheck(c, s.side)) out->m[out->n++] = ps.m[i];
  }
}

inline bool InsufficientMaterial(const State& s) {
  int minors = 0;
  for (int i = 0; i < 64; ++i) {
    int t = s.sq[i] & 7;
    if (t == kPawn || t == kRook || t == kQueen) return false;
    if (t == kKnight || t == kBishop) ++minors;
  }
  return minors <= 1;
}
inline Status GetStatus(const State& s) {
  MoveList l;
  GenLegal(s, &l);
  if (l.n == 0) return InCheck(s, s.side) ? kCheckmate : kStalemate;
  if (s.halfmove >= 100) return kDrawFifty;
  if (InsufficientMaterial(s)) return kDrawMaterial;
  return kOngoing;
}

// ---------------- Bot ----------------
inline int PieceValue(int t) {
  static const int v[7] = {0, 100, 320, 330, 500, 900, 0};
  return v[t];
}
inline int Evaluate(const State& s) {  // desde el punto de vista de quien mueve
  int score = 0;
  for (int i = 0; i < 64; ++i) {
    int p = s.sq[i];
    if (!p) continue;
    int t = p & 7, black = (p >> 3) & 1;
    int r = i >> 3, f = i & 7;
    int rr = black ? 7 - r : r;
    int cdist = std::max(std::abs(2 * f - 7), std::abs(2 * r - 7));
    int v = PieceValue(t);
    if (t == kPawn) v += rr * 6 + ((f >= 2 && f <= 5) ? rr * 2 : 0);
    else if (t == kKnight || t == kBishop) v += (7 - cdist) * 4;
    else if (t == kQueen) v += (7 - cdist);
    else if (t == kKing) v += (rr == 0 && (f <= 2 || f >= 6)) ? 18 : (rr == 0 ? 0 : -12 * rr);
    else if (t == kRook) v += (rr == 6) ? 15 : 0;
    score += black ? -v : v;
  }
  return s.side ? -score : score;
}

struct Searcher {
  const std::atomic<bool>* cancel = nullptr;
  std::chrono::steady_clock::time_point deadline;
  long nodes = 0;
  bool aborted = false;

  bool Stop() {
    if ((++nodes & 2047) == 0) {
      if ((cancel && cancel->load()) || std::chrono::steady_clock::now() > deadline) aborted = true;
    }
    return aborted;
  }
  static int OrderScore(const State& s, const Move& m) {
    int sc = 0;
    if (m.flags & kFlagCapture) {
      int victim = (m.flags & kFlagEp) ? kPawn : (s.sq[m.to] & 7);
      sc += 10 * PieceValue(victim) - PieceValue(s.sq[m.from] & 7) + 1000;
    }
    if (m.promo) sc += PieceValue(m.promo) + 900;
    return sc;
  }
  static void Score(const State& s, const MoveList& l, int* sc) {
    for (int i = 0; i < l.n; ++i) sc[i] = OrderScore(s, l.m[i]);
  }
  static void PickBest(MoveList* l, int* sc, int i) {
    int b = i;
    for (int j = i + 1; j < l->n; ++j) if (sc[j] > sc[b]) b = j;
    if (b != i) { std::swap(l->m[i], l->m[b]); std::swap(sc[i], sc[b]); }
  }
  int Quiesce(const State& s, int alpha, int beta, int ply) {
    if (Stop()) return 0;
    int stand = Evaluate(s);
    if (stand >= beta) return stand;
    if (stand > alpha) alpha = stand;
    if (ply > 10) return alpha;
    MoveList l;
    GenPseudo(s, &l, true);
    int sc[256];
    Score(s, l, sc);
    for (int i = 0; i < l.n; ++i) {
      PickBest(&l, sc, i);
      State c = s;
      Apply(c, l.m[i]);
      if (InCheck(c, s.side)) continue;
      int v = -Quiesce(c, -beta, -alpha, ply + 1);
      if (aborted) return 0;
      if (v >= beta) return v;
      if (v > alpha) alpha = v;
    }
    return alpha;
  }
  int Search(const State& s, int depth, int alpha, int beta, int ply) {
    if (Stop()) return 0;
    if (depth <= 0) return Quiesce(s, alpha, beta, ply);
    MoveList l;
    GenPseudo(s, &l);
    int sc[256];
    Score(s, l, sc);
    int legal = 0, best = -100000;
    for (int i = 0; i < l.n; ++i) {
      PickBest(&l, sc, i);
      State c = s;
      Apply(c, l.m[i]);
      if (InCheck(c, s.side)) continue;
      ++legal;
      int v = -Search(c, depth - 1, -beta, -alpha, ply + 1);
      if (aborted) return 0;
      if (v > best) best = v;
      if (v > alpha) alpha = v;
      if (alpha >= beta) break;
    }
    if (!legal) return InCheck(s, s.side) ? -30000 + ply : 0;
    return best;
  }
};

// level: 0 facil, 1 medio, 2 dificil. Devuelve false si no hay jugadas o se cancelo.
inline bool ChooseMove(const State& s, int level, const std::atomic<bool>* cancel, Move* result) {
  MoveList legal;
  GenLegal(s, &legal);
  if (legal.n == 0) return false;
  static const int kDepth[3] = {1, 3, 6};
  static const int kNoise[3] = {120, 12, 3};
  static const int kMillis[3] = {300, 1500, 2500};
  level = std::max(0, std::min(2, level));
  Searcher se;
  se.cancel = cancel;
  se.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kMillis[level]);
  Move best = legal.m[std::rand() % legal.n];
  for (int d = 1; d <= kDepth[level]; ++d) {
    int sc[256];
    Move cur_best = legal.m[0];
    int cur_score = -100000;
    Searcher::Score(s, legal, sc);
    for (int i = 0; i < legal.n; ++i) Searcher::PickBest(&legal, sc, i);
    for (int i = 0; i < legal.n; ++i) {
      State c = s;
      Apply(c, legal.m[i]);
      int v = -se.Search(c, d - 1, -100000, 100000, 1);
      if (se.aborted) break;
      v += (std::rand() % (kNoise[level] * 2 + 1)) - kNoise[level];
      if (v > cur_score) { cur_score = v; cur_best = legal.m[i]; }
    }
    if (se.aborted) break;
    best = cur_best;
    for (int i = 0; i < legal.n; ++i)
      if (legal.m[i].from == best.from && legal.m[i].to == best.to && legal.m[i].promo == best.promo) {
        std::swap(legal.m[0], legal.m[i]);
        break;
      }
    if (cur_score > 25000) break;
  }
  if (cancel && cancel->load()) return false;
  *result = best;
  return true;
}

}  // namespace chess
}  // namespace vros
#endif  // VROS_CHESS_ENGINE_H_
