#!/usr/bin/env python3
# TimeDist.py: compare NumPy vs randompack distributions (ns/value)

import argparse
import os
import platform
import random
import sys
import time
from timeit import Timer

import numpy as np

try:
  from scipy.stats import skewnorm
except ImportError:
  skewnorm = None

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path = [p for p in sys.path if os.path.abspath(p or os.getcwd()) != ROOT]

import randompack as rp


def time_dist(expr: str, rng, chunk: int, bench_time: float, out=None) -> float:
  # Timer compiles the draw directly into the loop. Keep the RNG, batch size
  # and output array local and do no extra work on each returned array.
  timer = Timer("x = " + expr, setup="rng, n, out = inputs",
                globals={"inputs": (rng, chunk, out), "skewnorm": skewnorm})
  reps = max(1, 1_000_000 // chunk)
  elapsed = 0.0
  calls = 0
  while elapsed < bench_time:
    elapsed += timer.timeit(number=reps)
    calls += reps
  return 1e9 * elapsed / (calls * chunk)


def make_dists(preallocated: bool):
  dest = "out=out" if preallocated else "size=n"
  return [
    ("unif(0,1)", "rng.random(n)", f"rng.unif({dest})"),
    ("unif(2,5)", "rng.uniform(2.0, 5.0, n)", f"rng.unif({dest}, a=2, b=5)"),
    ("std.normal", "rng.standard_normal(n)", f"rng.normal({dest})"),
    ("normal(2,3)", "rng.normal(2.0, 3.0, n)", f"rng.normal({dest}, mu=2, sigma=3)"),
    ("std.exp", "rng.exponential(1.0, n)", f"rng.exp({dest}, scale=1)"),
    ("exp(2)", "rng.exponential(2.0, n)", f"rng.exp({dest}, scale=2)"),
    ("lognormal(0,1)", "rng.lognormal(0.0, 1.0, n)",
     f"rng.lognormal({dest}, mu=0, sigma=1)"),
    ("skew-normal(0,1,5)", "skewnorm.rvs(5.0, loc=0.0, scale=1.0, size=n, random_state=rng)",
     f"rng.skew_normal({dest}, mu=0, sigma=1, alpha=5)"),
    ("gumbel(0,1)", "rng.gumbel(0.0, 1.0, n)", f"rng.gumbel({dest}, mu=0, beta=1)"),
    # NumPy returns a Pareto variate shifted by -1.
    ("pareto(1,2)", "rng.pareto(2.0, n) + 1.0", f"rng.pareto({dest}, xm=1, alpha=2)"),
    ("gamma(2,3)", "rng.gamma(2.0, 3.0, n)", f"rng.gamma({dest}, shape=2, scale=3)"),
    ("gamma(0.5,2)", "rng.gamma(0.5, 2.0, n)", f"rng.gamma({dest}, shape=0.5, scale=2)"),
    ("beta(2,5)", "rng.beta(2.0, 5.0, n)", f"rng.beta({dest}, a=2, b=5)"),
    ("chi2(5)", "rng.chisquare(5.0, n)", f"rng.chi2({dest}, nu=5)"),
    ("t(10)", "rng.standard_t(10.0, n)", f"rng.t({dest}, nu=10)"),
    ("F(5,10)", "rng.f(5.0, 10.0, n)", f"rng.f({dest}, nu1=5, nu2=10)"),
    ("weibull(2,3)", "3.0*rng.weibull(2.0, n)", f"rng.weibull({dest}, shape=2, scale=3)"),
    ("weibull(3,4)", "4.0*rng.weibull(3.0, n)", f"rng.weibull({dest}, shape=3, scale=4)"),
  ]


def main() -> None:
  parser = argparse.ArgumentParser(
    description="Compare NumPy/SciPy and randompack distributions (ns/value)")
  parser.add_argument("engine", nargs="?", default="",
                      help="engine name (default x256++simd)")
  parser.add_argument("-t", type=float, default=0.2, dest="bench_time",
                      help="benchmark time per case (seconds)")
  parser.add_argument("-c", type=int, default=4096, dest="chunk",
                      help="chunk size (values per call)")
  parser.add_argument("-o", action="store_true", dest="out",
                      help="fill a preallocated Randompack array with out=")
  parser.add_argument("-b", action="store_true", dest="bitexact",
                      help="use Randompack's bit-exact mode")
  parser.add_argument("-s", type=int, default=None, dest="seed",
                      help="fixed seed (default random seed per case)")
  args = parser.parse_args()

  engine = args.engine if args.engine else "x256++simd"
  chunk = args.chunk
  bench_time = args.bench_time

  if chunk < 1 or not (0 < bench_time < float("inf")):
    parser.error("chunk size and benchmark time must be positive and finite")
  np_rng = np.random.default_rng()
  rp_rng = rp.Rng(engine, bitexact=args.bitexact)
  out = np.empty(chunk, dtype=np.float64) if args.out else None

  t0 = time.perf_counter()
  while time.perf_counter() - t0 < 0.1:
    if args.out:
      rp_rng.unif(out=out)
    else:
      rp_rng.unif(size=chunk)
    np_rng.random(chunk)
  warm = time.perf_counter() - t0

  print(f"Platform:  {platform.platform()}")
  print(f"Engine:    {engine}")
  if args.out:
    print("Output:    Randompack reuses a preallocated array, NumPy/SciPy allocate")
  print(f"Warmup:    {warm:.3f} s")
  print(f"Time/case: {bench_time:.3f} s\n")

  print(f"{'DISTRIBUTION':<18} {'NUMPY/SCIPY':>10} {'RANDOMPACK':>11} {'FACTOR':>7}")
  for name, np_expr, rp_expr in make_dists(args.out):
    case_seed = args.seed
    if case_seed is None:
      case_seed = random.randint(0, 2**31 - 1)
    np_rng = np.random.default_rng(case_seed)
    rp_rng.seed(case_seed)
    if skewnorm is None and np_expr.startswith("skewnorm."):
      raise RuntimeError("SciPy is required for skew-normal in TimeDist.py")
    np_ns = time_dist(np_expr, np_rng, chunk, bench_time)
    rp_ns = time_dist(rp_expr, rp_rng, chunk, bench_time, out)
    factor = np_ns / rp_ns if rp_ns > 0 else float("nan")
    print(f"{name:<18} {np_ns:10.2f} {rp_ns:11.2f} {factor:7.2f}")


if __name__ == "__main__":
  main()
