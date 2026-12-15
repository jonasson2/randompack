# TimeDist.R
# Compare base R, dqrng, and randompack distributions (ns/value)

if (!requireNamespace("randompack", quietly = TRUE)) {
  stop("Package 'randompack' is required. Install it before running.")
}
if (!requireNamespace("dqrng", quietly = TRUE)) {
  stop("Package 'dqrng' is required. Install it before running.")
}

args <- commandArgs(trailingOnly = TRUE)
chunk <- 4096L
engine <- ""
bitexact <- FALSE
bench_time <- 0.2
seed <- NA_integer_

print_help <- function() {
  cat("Usage: Rscript TimeDist.R [-h] [-b] [-c chunk] [-e engine] [-t sec] [-s seed] [engine]\n")
  cat("  -h         Show this help message\n")
  cat("  -b         Use Randompack's bit-exact mode\n")
  cat("  -c chunk   Set chunk size (default 4096)\n")
  cat("  -e engine  Set RNG engine (default x256++simd)\n")
  cat("  -t sec     Set time per case in seconds (default 0.2)\n")
  cat("  -s seed    Set fixed seed (default random seed per case)\n")
}

i <- 1L
while (i <= length(args)) {
  arg <- args[[i]]
  if (arg == "-h") {
    print_help()
    quit(save="no", status=0)
  } else if (arg == "-b") {
    bitexact <- TRUE
  } else if (arg == "-c") {
    if (i == length(args)) {
      stop("Use -c <chunk> with a following positive integer.")
    }
    i <- i + 1L
    chunk <- as.integer(args[[i]])
    if (is.na(chunk) || chunk <= 0L) {
      stop("Chunk size must be a positive integer.")
    }
  } else if (arg == "-e") {
    if (i == length(args)) {
      stop("Use -e <engine> with a following engine name.")
    }
    i <- i + 1L
    engine <- args[[i]]
  } else if (arg == "-t") {
    if (i == length(args)) {
      stop("Use -t <sec> with a following positive number.")
    }
    i <- i + 1L
    bench_time <- as.numeric(args[[i]])
    if (is.na(bench_time) || bench_time <= 0) {
      stop("Time per case must be a positive number.")
    }
  } else if (arg == "-s") {
    if (i == length(args)) {
      stop("Use -s <seed> with a following integer.")
    }
    i <- i + 1L
    seed <- as.integer(args[[i]])
    if (is.na(seed)) {
      stop("Seed must be an integer.")
    }
  } else if (startsWith(arg, "-")) {
    stop(sprintf("Unknown option: %s", arg))
  } else if (!nzchar(engine)) {
    engine <- arg
  } else {
    stop(sprintf("Unexpected argument: %s", arg))
  }
  i <- i + 1L
}

if (!nzchar(engine)) {
  engine <- "x256++simd"
}

rng <- randompack::randompack_rng(engine=engine, bitexact=bitexact)

reps = max(1, floor(1e6 / chunk))

cat(sprintf("Platform:  %s\n", R.version$platform))
cat(sprintf("Engine:    %s\n", engine))
cat(sprintf("Chunk:     %d\n", chunk))
cat(sprintf("Time/case: %.3f s\n", bench_time))

# Insert the quoted draw in the loop and compile it once before timing.
# This retains normal method lookup, including rng$unif(chunk) in R6.
time_dist = function(draw, chunk, reps, bench_time) {
  measure <- compiler::cmpfun(eval(bquote(function(chunk, reps, bench_time) {
    calls <- 0
    t0 <- proc.time()[["elapsed"]]
    repeat {
      for (i in 1:reps) {
        x <- .(draw)
      }
      calls <- calls + reps
      elapsed <- proc.time()[["elapsed"]] - t0
      if (elapsed >= bench_time) break
    }
    stopifnot(length(x) == chunk)
    1e9 * elapsed / (calls * chunk)
  })))
  measure(chunk, reps, bench_time)
}

warmup = function(seconds) {
  t0 <- proc.time()[["elapsed"]]
  while ((proc.time()[["elapsed"]] - t0) < seconds) {
    rng$unif(1000)
    runif(1000)
  }
  proc.time()[["elapsed"]] - t0
}

warm = warmup(0.1)
cat(sprintf("Warmup:    %.3f s\n\n", warm))

dist_names = c(
  "u01",
  "unif(2,5)",
  "norm",
  "normal(2,3)",
  "exp(1)",
  "exp(2)",
  "lognormal(0,1)",
  "skew_norm(0,1,2)",
  "gumbel(0,1)",
  "pareto(1,2)"
)
dist_width = max(nchar(c("DISTRIBUTION", dist_names)))
header_fmt = paste0("%-", dist_width, "s %10s %11s %10s %8s %8s\n")
row_fmt = paste0("%-", dist_width, "s %10.2f %11.2f %10s %8.2f %8s\n")
rp_only_fmt = paste0("%-", dist_width, "s %10s %11.2f %10s %8s %8s\n")

cat(sprintf(header_fmt, "DISTRIBUTION", "BASE-R", "RANDOMPACK", "DQRNG",
            "FACTOR-B", "FACTOR-D"))

old_kind <- RNGkind()
draw_seed <- function() {
  if (!is.na(seed)) {
    return(seed)
  }
  sample.int(.Machine$integer.max, 1L)
}

restore_rng <- function(case_seed) {
  RNGkind(kind=old_kind[1], normal.kind=old_kind[2], sample.kind=old_kind[3])
  set.seed(case_seed)
  rng$seed(case_seed)
}

run_case = function(name, draw_base, draw_rp, draw_dqrng=NULL, use_dqset=FALSE) {
  case_seed = draw_seed()
  restore_rng(case_seed)
  rp_ns = time_dist(draw_rp, chunk, reps, bench_time)
  restore_rng(case_seed)
  base_ns = time_dist(draw_base, chunk, reps, bench_time)
  factor_b = base_ns / rp_ns
  if (is.null(draw_dqrng)) {
    dqrng_str = sprintf("%10s", "")
    factor_d_str = sprintf("%8s", "")
  } else {
    if (use_dqset) dqrng::dqset.seed(case_seed)
    dqrng_ns = time_dist(draw_dqrng, chunk, reps, bench_time)
    dqrng_str = sprintf("%10.2f", dqrng_ns)
    factor_d_str = sprintf("%8.2f", dqrng_ns / rp_ns)
  }
  cat(sprintf(row_fmt,
              name, base_ns, rp_ns, dqrng_str, factor_b, factor_d_str))
}

run_case("u01",
         quote(runif(chunk)),
         quote(rng$unif(chunk)),
         quote(dqrng::dqrunif(chunk)),
         use_dqset=TRUE)

run_case("unif(2,5)",
         quote(runif(chunk, min=2, max=5)),
         quote(rng$unif(chunk, 2, 5)),
         quote(dqrng::dqrunif(chunk, min=2, max=5)),
         use_dqset=TRUE)

run_case("norm",
         quote(rnorm(chunk)),
         quote(rng$normal(chunk)),
         quote(dqrng::dqrnorm(chunk)),
         use_dqset=TRUE)

run_case("normal(2,3)",
         quote(rnorm(chunk, mean=2, sd=3)),
         quote(rng$normal(chunk, 2, 3)),
         quote(dqrng::dqrnorm(chunk, mean=2, sd=3)),
         use_dqset=TRUE)

run_case("exp(1)",
         quote(rexp(chunk, rate=1)),
         quote(rng$exp(chunk, 1)),
         quote(dqrng::dqrexp(chunk, rate=1)),
         use_dqset=TRUE)

run_case("exp(2)",
         quote(rexp(chunk, rate=1/2)),
         quote(rng$exp(chunk, 2)),
         quote(dqrng::dqrexp(chunk, rate=1/2)),
         use_dqset=TRUE)

run_case_rp_only = function(name, draw_rp) {
  case_seed = draw_seed()
  restore_rng(case_seed)
  rp_ns = time_dist(draw_rp, chunk, reps, bench_time)
  dqrng_str = sprintf("%10s", "")
  factor_d_str = sprintf("%8s", "")
  cat(sprintf(rp_only_fmt,
              name, "-", rp_ns, dqrng_str, "-", factor_d_str))
}

run_case("lognormal(0,1)",
         quote(rlnorm(chunk, meanlog=0, sdlog=1)),
         quote(rng$lognormal(chunk, 0, 1)))

run_case_rp_only("skew_norm(0,1,2)",
                 quote(rng$skew_normal(chunk, 0, 1, 2)))

run_case_rp_only("gumbel(0,1)",
                 quote(rng$gumbel(chunk, 0, 1)))

run_case_rp_only("pareto(1,2)",
                 quote(rng$pareto(chunk, 1, 2)))

run_case("gamma(2,3)",
         quote(rgamma(chunk, shape=2, scale=3)),
         quote(rng$gamma(chunk, 2, 3)))

run_case("beta(2,5)",
         quote(rbeta(chunk, shape1=2, shape2=5)),
         quote(rng$beta(chunk, 2, 5)))

run_case("chi2(5)",
         quote(rchisq(chunk, df=5)),
         quote(rng$chi2(chunk, 5)))

run_case("t(10)",
         quote(rt(chunk, df=10)),
         quote(rng$t(chunk, 10)))

run_case("F(5,10)",
         quote(rf(chunk, df1=5, df2=10)),
         quote(rng$f(chunk, 5, 10)))

run_case("weibull(2,3)",
         quote(rweibull(chunk, shape=2, scale=3)),
         quote(rng$weibull(chunk, 2, 3)))

run_case("weibull(3,4)",
         quote(rweibull(chunk, shape=3, scale=4)),
         quote(rng$weibull(chunk, 3, 4)))
