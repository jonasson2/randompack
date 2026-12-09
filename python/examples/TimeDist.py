#!/usr/bin/env python3
# TimeDist.py: compare NumPy vs randompack distributions (ns/value)

import argparse
import os
import platform
import random
import sys
import time
from dataclasses import dataclass, field
from functools import partial
from typing import Callable, List

import numpy as np

try:
  from scipy.stats import skewnorm
except ImportError:
  skewnorm = None

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path = [p for p in sys.path if os.path.abspath(p or os.getcwd()) != ROOT]

import randompack as rp


@dataclass
class Dist:
  name: str
  np_fn: Callable[[np.random.Generator, int], np.ndarray]
  rp_fn: Callable[..., np.ndarray]
  rp_params: dict[str, float] = field(default_factory=dict)


def compute_reps(chunk: int) -> int:
  return max(1, 1_000_000 // chunk)


def time_dist(fn: Callable[[], np.ndarray], chunk: int,
              bench_time: float) -> float:
  reps = compute_reps(chunk)
  calls = 0
  t0 = time.perf_counter()
  t = t0
  while t - t0 < bench_time:
    for _ in range(reps):
      x = fn()
      sink = x[chunk - 1]
    calls += reps
    t = time.perf_counter()
  total_vals = calls * chunk
  if total_vals <= 0:
    return float("nan")
  return 1e9 * (t - t0) / total_vals


def make_dists(rp_rng: rp.Rng) -> List[Dist]:
  def np_u01(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.random(n)

  def np_unif_2_5(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.uniform(2.0, 5.0, n)

  def np_norm(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.standard_normal(n)

  def np_normal_2_3(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.normal(2.0, 3.0, n)

  def np_exp_1(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.exponential(1.0, n)

  def np_exp_2(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.exponential(2.0, n)

  def np_logn_0_1(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.lognormal(0.0, 1.0, n)

  def sp_skew_normal_0_1_5(rng: np.random.Generator, n: int) -> np.ndarray:
    if skewnorm is None:
      raise RuntimeError("SciPy is required for skew-normal in TimeDist.py")
    return skewnorm.rvs(5.0, loc=0.0, scale=1.0, size=n, random_state=rng)

  def np_gumbel_0_1(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.gumbel(0.0, 1.0, n)

  def np_pareto_1_2(rng: np.random.Generator, n: int) -> np.ndarray:
    # Pareto Type I with xm=1, alpha=2: X = xm*(1+Y) where Y ~ Pareto(alpha).
    return rng.pareto(2.0, n) + 1.0

  def np_gamma_2_3(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.gamma(2.0, 3.0, n)

  def np_chi2_5(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.chisquare(5.0, n)

  def np_beta_2_5(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.beta(2.0, 5.0, n)

  def np_t_10(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.standard_t(10.0, n)

  def np_f_5_10(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.f(5.0, 10.0, n)

  def np_gamma_0_5_2(rng: np.random.Generator, n: int) -> np.ndarray:
    return rng.gamma(0.5, 2.0, n)

  def np_weibull_2_3(rng: np.random.Generator, n: int) -> np.ndarray:
    return 3.0*rng.weibull(2.0, n)

  def np_weibull_3_4(rng: np.random.Generator, n: int) -> np.ndarray:
    return 4.0*rng.weibull(3.0, n)

  return [
    Dist("unif(0,1)", np_u01, rp_rng.unif),
    Dist("unif(2,5)", np_unif_2_5, rp_rng.unif, dict(a=2, b=5)),
    Dist("std.normal", np_norm, rp_rng.normal),
    Dist("normal(2,3)", np_normal_2_3, rp_rng.normal, dict(mu=2, sigma=3)),
    Dist("std.exp", np_exp_1, rp_rng.exp, dict(scale=1)),
    Dist("exp(2)", np_exp_2, rp_rng.exp, dict(scale=2)),
    Dist("lognormal(0,1)", np_logn_0_1, rp_rng.lognormal, dict(mu=0, sigma=1)),
    Dist("skew-normal(0,1,5)", sp_skew_normal_0_1_5, rp_rng.skew_normal, dict(mu=0, sigma=1, alpha=5)),
    Dist("gumbel(0,1)", np_gumbel_0_1, rp_rng.gumbel, dict(mu=0, beta=1)),
    Dist("pareto(1,2)", np_pareto_1_2, rp_rng.pareto, dict(xm=1, alpha=2)),
    Dist("gamma(2,3)", np_gamma_2_3, rp_rng.gamma, dict(shape=2, scale=3)),
    Dist("gamma(0.5,2)", np_gamma_0_5_2, rp_rng.gamma, dict(shape=0.5, scale=2)),
    Dist("beta(2,5)", np_beta_2_5, rp_rng.beta, dict(a=2, b=5)),
    Dist("chi2(5)", np_chi2_5, rp_rng.chi2, dict(nu=5)),
    Dist("t(10)", np_t_10, rp_rng.t, dict(nu=10)),
    Dist("F(5,10)", np_f_5_10, rp_rng.f, dict(nu1=5, nu2=10)),
    Dist("weibull(2,3)", np_weibull_2_3, rp_rng.weibull, dict(shape=2, scale=3)),
    Dist("weibull(3,4)", np_weibull_3_4, rp_rng.weibull, dict(shape=3, scale=4)),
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

  np_rng = np.random.default_rng()
  rp_rng = rp.Rng(engine, bitexact=args.bitexact)
  rp_output = {"out": np.empty(chunk, dtype=np.float64)} if args.out else {"size": chunk}
  warm_rp = partial(rp_rng.unif, **rp_output)

  t0 = time.perf_counter()
  while time.perf_counter() - t0 < 0.1:
    warm_rp()
    np_rng.random(chunk)
  warm = time.perf_counter() - t0

  print(f"Platform:  {platform.platform()}")
  print(f"Engine:    {engine}")
  if args.out:
    print("Output:    Randompack reuses a preallocated array, NumPy/SciPy allocate")
  print(f"Warmup:    {warm:.3f} s")
  print(f"Time/case: {bench_time:.3f} s\n")

  print(f"{'DISTRIBUTION':<18} {'NUMPY/SCIPY':>10} {'RANDOMPACK':>11} {'FACTOR':>7}")
  for d in make_dists(rp_rng):
    case_seed = args.seed
    if case_seed is None:
      case_seed = random.randint(0, 2**31 - 1)
    np_rng = np.random.default_rng(case_seed)
    rp_rng.seed(case_seed)
    np_ns = time_dist(lambda: d.np_fn(np_rng, chunk), chunk, bench_time)
    rp_draw = partial(d.rp_fn, **d.rp_params, **rp_output)
    rp_ns = time_dist(rp_draw, chunk, bench_time)
    factor = np_ns / rp_ns if rp_ns > 0 else float("nan")
    print(f"{d.name:<18} {np_ns:10.2f} {rp_ns:11.2f} {factor:7.2f}")


if __name__ == "__main__":
  main()
