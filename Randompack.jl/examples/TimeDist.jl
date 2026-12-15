# TimeDist.jl
# Compare base/Distributions vs Randompack (ns/value)

using Random
using Distributions
using Randompack
using Printf

function compute_reps(chunk::Int)
  r = Int(floor(1e6 / chunk))
  return max(1, r)
end

function warmup!(seconds::Float64)
  t0 = time_ns()
  limit = Int(round(seconds * 1e9))
  x = 0.0
  while (time_ns() - t0) < limit
    @inbounds @simd for i in 1:1024
      x = x + i
    end
  end
  if x == -1.0
    println("warmup")
  end
  return nothing
end

@noinline function time_dist!(chunk::Int, reps::Int, bench_time::Float64,
                             fill!::F) where {F}
  calls = 0
  limit = Int(round(bench_time * 1e9))
  t0 = time_ns()
  while true
    for _ = 1:reps
      fill!()
    end
    calls += reps
    elapsed = time_ns() - t0
    if elapsed >= limit
      return elapsed / (calls * chunk)
    end
  end
end

function main()
  engine = ""
  chunk = 4096
  bench_time = 0.2
  bitexact = false
  seed = nothing
  i = 1
  while i <= length(ARGS)
    arg = ARGS[i]
    if arg == "-h" || arg == "--help"
      println("Usage: julia TimeDist.jl [engine] [-c chunk] [-t sec] [-b] [-s seed]")
      println("  engine     RNG engine name (default: x256++simd)")
      println("  -c chunk   number of draws per call (default: 4096)")
      println("  -t sec     time per case in seconds (default: 0.2)")
      println("  -b         use Randompack's bit-exact mode")
      println("  -s seed    fixed seed (default random seed per case)")
      return
    elseif arg == "-c" || arg == "--chunk"
      if i == length(ARGS)
        error("missing value for -c")
      end
      i += 1
      chunk = parse(Int, ARGS[i])
      if chunk <= 0
        error("chunk must be positive")
      end
    elseif arg == "-t"
      if i == length(ARGS)
        error("missing value for -t")
      end
      i += 1
      bench_time = parse(Float64, ARGS[i])
      if bench_time <= 0
        error("time per case must be positive")
      end
    elseif arg == "-b" || arg == "--bitexact"
      bitexact = true
    elseif arg == "-s"
      if i == length(ARGS)
        error("missing value for -s")
      end
      i += 1
      seed = parse(Int, ARGS[i])
    elseif startswith(arg, "-")
      error("unknown argument: " * arg)
    elseif engine == ""
      engine = arg
    else
      error("unexpected argument: " * arg)
    end
    i += 1
  end
  if isempty(engine)
    engine = "x256++simd"
  end

  reps = compute_reps(chunk)
  buf = Vector{Float64}(undef, chunk)

  rng = rng_create(engine; bitexact=bitexact)
  base_rng = Xoshiro()

  d_logn = LogNormal(0, 1)
  d_unif = Uniform(2, 5)
  d_norm = Normal(2, 3)
  d_exp2 = Exponential(2)
  d_gumbel = Gumbel(0, 1)
  d_pareto = Pareto(1, 2)
  d_skew = SkewNormal(0, 1, 5)
  d_gam = Gamma(2, 3)
  d_gam_0_5_2 = Gamma(0.5, 2)
  d_chi = Chisq(5)
  d_beta = Beta(2, 5)
  d_t = TDist(10)
  d_f = FDist(5, 10)
  d_w_2_3 = Weibull(2, 3)
  d_w_3_4 = Weibull(3, 4)

  # Warm the CPU once before measuring any cases.
  warmup!(0.1)

  @printf("Engine: %s\n", engine)
  @printf("%-18s %10s %11s %8s\n", "Distribution", "Base", "Randompack",
          "Factor")

  function run(name::String, fill_base!::Function, fill_rp!::Function)
    case_seed = seed === nothing ? rand(RandomDevice(), 1:typemax(Int32)) : seed
    Random.seed!(base_rng, case_seed)
    rng_seed!(rng, case_seed)
    # Compile each specialized timing loop with a single call before measuring.
    time_dist!(chunk, 1, 0.0, fill_base!)
    time_dist!(chunk, 1, 0.0, fill_rp!)
    Random.seed!(base_rng, case_seed)
    rng_seed!(rng, case_seed)
    base_ns = time_dist!(chunk, reps, bench_time, fill_base!)
    isfinite(buf[end]) || error("Nonfinite final draw for $name (Julia)")
    Random.seed!(base_rng, case_seed)
    rng_seed!(rng, case_seed)
    rp_ns = time_dist!(chunk, reps, bench_time, fill_rp!)
    isfinite(buf[end]) || error("Nonfinite final draw for $name (Randompack)")
    factor = base_ns / rp_ns
    @printf("%-18s %10.2f %11.2f %8.2f\n", name, base_ns, rp_ns, factor)
  end

  run("unif(0,1)",
      () -> rand!(base_rng, buf),
      () -> random_unif!(rng, buf))
  run("unif(2,5)",
      () -> rand!(base_rng, d_unif, buf),
      () -> random_unif!(rng, buf; a=2, b=5))
  run("std.normal",
      () -> randn!(base_rng, buf),
      () -> random_normal!(rng, buf))
  run("normal(2,3)",
      () -> rand!(base_rng, d_norm, buf),
      () -> random_normal!(rng, buf; mu=2, sigma=3))
  run("std.exp",
      () -> randexp!(base_rng, buf),
      () -> random_exp!(rng, buf; scale=1))
  run("exp(2)",
      () -> rand!(base_rng, d_exp2, buf),
      () -> random_exp!(rng, buf; scale=2))
  run("lognormal(0,1)",
      () -> rand!(base_rng, d_logn, buf),
      () -> random_lognormal!(rng, buf; mu=0, sigma=1))
  run("skew-normal(0,1,5)",
      () -> rand!(base_rng, d_skew, buf),
      () -> random_skew_normal!(rng, buf; mu=0, sigma=1, alpha=5))
  run("gumbel(0,1)",
      () -> rand!(base_rng, d_gumbel, buf),
      () -> random_gumbel!(rng, buf; mu=0, beta=1))
  run("pareto(1,2)",
      () -> rand!(base_rng, d_pareto, buf),
      () -> random_pareto!(rng, buf; xm=1, alpha=2))
  run("gamma(2,3)",
      () -> rand!(base_rng, d_gam, buf),
      () -> random_gamma!(rng, buf; shape=2, scale=3))
  run("gamma(0.5,2)",
      () -> rand!(base_rng, d_gam_0_5_2, buf),
      () -> random_gamma!(rng, buf; shape=0.5, scale=2))
  run("beta(2,5)",
      () -> rand!(base_rng, d_beta, buf),
      () -> random_beta!(rng, buf; a=2, b=5))
  run("chi2(5)",
      () -> rand!(base_rng, d_chi, buf),
      () -> random_chi2!(rng, buf; nu=5))
  run("t(10)",
      () -> rand!(base_rng, d_t, buf),
      () -> random_t!(rng, buf; nu=10))
  run("F(5,10)",
      () -> rand!(base_rng, d_f, buf),
      () -> random_f!(rng, buf; nu1=5, nu2=10))
  run("weibull(2,3)",
      () -> rand!(base_rng, d_w_2_3, buf),
      () -> random_weibull!(rng, buf; shape=2, scale=3))
  run("weibull(3,4)",
      () -> rand!(base_rng, d_w_3_4, buf),
      () -> random_weibull!(rng, buf; shape=3, scale=4))
end

main()
