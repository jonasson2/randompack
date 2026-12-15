import numpy as np
import pytest

import randompack as rp


def pick_engine():
    engs = rp.engines()
    if "pcg64" in engs:
        return "pcg64"
    if "x256++simd" in engs:
        return "x256++simd"
    return next(iter(engs.keys()))


def assert_finite(x):
    assert np.all(np.isfinite(x))


@pytest.mark.parametrize("dtype, normal, beta", [
    (np.float64, "-0x1.16c06d285c1b8p+0", ("0x1.0334ad88d4421p-1", "0x1.10618c7b094afp-6")),
    (np.float32, "0x1.bd04b4p+1", ("0x1.e59f28p-2", "0x1.ccfefap-4")),
])
def test_bitexact_univariate_reference(dtype, normal, beta):
    # Reference C draws with floating-point contraction disabled.
    rng = rp.Rng("x256++simd", bitexact=True)
    rng.seed(123)
    rng.unif(5, dtype=dtype)
    assert rng.normal(5, mu=2, sigma=3, dtype=dtype)[0] == float.fromhex(normal)
    draws = rng.beta(5, a=2, b=5, dtype=dtype)
    np.testing.assert_array_equal(draws[2:4], [float.fromhex(value) for value in beta])


def test_unif_normal_float64():
    rng = rp.Rng(pick_engine())
    rng.seed(123)
    x = rng.unif()
    assert np.isscalar(x)
    x = rng.unif(100)
    assert np.all((0 <= x) & (x <= 1))
    assert_finite(x)
    a = np.empty((7, 11), dtype=np.float64)
    rng.unif(out=a)
    assert np.all((0 <= a) & (a <= 1))
    assert_finite(a)

    rng.seed(123)
    x = rng.unif(100, a=-1.0, b=2.0)
    assert np.all((-1 <= x) & (x <= 2))
    assert_finite(x)
    a = np.empty((7, 11), dtype=np.float64)
    rng.unif(out=a, a=-3.0, b=-2.0)
    assert np.all((-3 <= a) & (a <= -2))
    assert_finite(a)

    rng.seed(123)
    x = rng.normal(100, mu=0.0, sigma=1.0)
    assert_finite(x)
    a = np.empty((7, 11), dtype=np.float64)
    rng.normal(out=a, mu=2.0, sigma=3.0)
    assert_finite(a)


def test_unif_normal_float32():
    rng = rp.Rng(pick_engine())
    rng.seed(123)
    x = rng.unif(100, dtype=np.float32)
    assert x.dtype == np.float32
    assert np.all((0 <= x) & (x <= 1))
    assert_finite(x)
    a = np.empty((7, 11), dtype=np.float32)
    rng.unif(out=a)
    assert np.all((0 <= a) & (a <= 1))
    assert_finite(a)

    rng.seed(123)
    x = rng.unif(100, a=-1.0, b=2.0, dtype=np.float32)
    assert x.dtype == np.float32
    assert np.all((-1 <= x) & (x <= 2))
    assert_finite(x)
    a = np.empty((7, 11), dtype=np.float32)
    rng.unif(out=a, a=-3.0, b=-2.0)
    assert np.all((-3 <= a) & (a <= -2))
    assert_finite(a)

    rng.seed(123)
    x = rng.normal(100, mu=0.0, sigma=1.0, dtype=np.float32)
    assert x.dtype == np.float32
    assert_finite(x)
    a = np.empty((7, 11), dtype=np.float32)
    rng.normal(out=a, mu=2.0, sigma=3.0)
    assert_finite(a)


@pytest.mark.parametrize("size", [0, 1, 16, (), (2, 3), np.int64(4)])
def test_float_output_matches_allocated_draws(size):
    rng = rp.Rng(pick_engine())
    rng.seed(123)
    draws = rng.normal(size)
    out = np.empty(size, dtype=np.float64)
    assert draws.shape == out.shape
    assert draws.dtype == out.dtype
    rng.seed(123)
    assert rng.normal(out=out) is out
    np.testing.assert_array_equal(draws, out)


def test_float_output_validation():
    rng = rp.Rng(pick_engine())
    for dtype in (np.float32, np.float64):
        swapped = np.dtype(dtype).newbyteorder("S")
        with pytest.raises(TypeError, match="out must be float32 or float64"):
            rng.unif(out=np.empty(4, dtype=swapped))
    out = np.empty(4)
    with pytest.raises(ValueError, match="contiguous"):
        rng.unif(out=out[::2])
    out.flags.writeable = False
    with pytest.raises(ValueError, match="writable"):
        rng.unif(out=out)


def test_other_continuous_float64():
    rng = rp.Rng(pick_engine())
    rng.seed(123)
    x = rng.exp()
    assert np.isscalar(x)
    x = rng.lognormal(100, mu=0.0, sigma=1.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.exp(100, scale=1.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.gamma(100, shape=2.0, scale=1.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.chi2(100, nu=5.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.t(100, nu=5.0)
    assert_finite(x)
    x = rng.f(100, nu1=5.0, nu2=7.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.gumbel(100, mu=0.0, beta=1.0)
    assert_finite(x)
    x = rng.pareto(100, xm=2.0, alpha=1.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.weibull(100, shape=2.0, scale=1.0)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.skew_normal(100, mu=0.0, sigma=1.0, alpha=2.0)
    assert_finite(x)
    x = rng.beta(100, a=2.0, b=3.0)
    assert np.all((0 <= x) & (x <= 1))
    assert_finite(x)


def test_other_continuous_float32():
    rng = rp.Rng(pick_engine())
    rng.seed(123)
    x = rng.lognormal(100, mu=0.0, sigma=1.0, dtype=np.float32)
    assert x.dtype == np.float32
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.exp(100, scale=1.0, dtype=np.float32)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.gamma(100, shape=2.0, scale=1.0, dtype=np.float32)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.chi2(100, nu=5.0, dtype=np.float32)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.t(100, nu=5.0, dtype=np.float32)
    assert_finite(x)
    x = rng.f(100, nu1=5.0, nu2=7.0, dtype=np.float32)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.gumbel(100, mu=0.0, beta=1.0, dtype=np.float32)
    assert_finite(x)
    x = rng.pareto(100, xm=2.0, alpha=1.0, dtype=np.float32)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.weibull(100, shape=2.0, scale=1.0, dtype=np.float32)
    assert np.all(x >= 0)
    assert_finite(x)
    x = rng.skew_normal(100, mu=0.0, sigma=1.0, alpha=2.0, dtype=np.float32)
    assert_finite(x)
    x = rng.beta(100, a=2.0, b=3.0, dtype=np.float32)
    assert np.all((0 <= x) & (x <= 1))
    assert_finite(x)


def test_mvn():
    rng = rp.Rng(pick_engine())
    rng.seed(123)
    Sigma = np.array([[1.0, 0.2], [0.2, 2.0]], dtype=np.float64)
    x = rng.mvn(5, Sigma)
    assert x.shape == (5, 2)
    assert_finite(x)
    mu = np.array([1.0, 2.0], dtype=np.float64)
    y = rng.mvn(3, Sigma, mu=mu)
    assert y.shape == (3, 2)
    assert_finite(y)
    z = np.empty((4, 2), dtype=np.float64)
    rng.mvn(Sigma=Sigma, mu=mu, out=z)
    assert z.shape == (4, 2)
    assert_finite(z)
    with np.testing.assert_raises(ValueError):
        rng.mvn(2, np.ones((2, 3)))
    with np.testing.assert_raises(ValueError):
        rng.mvn(2, Sigma, mu=np.array([1.0]))


@pytest.mark.parametrize("bitexact", [False, True])
def test_mvn_draw_order(bitexact):
    rng = rp.Rng("x256++simd", bitexact=bitexact)
    rng.seed(123)
    ref = rng.duplicate()
    n, d = 1003, 2
    expected = np.column_stack([ref.normal(n) for _ in range(d)])
    out = np.empty((n, d))
    assert rng.mvn(Sigma=np.eye(d), out=out) is out
    np.testing.assert_array_equal(out, expected)
    assert rng.raw(8) == ref.raw(8)


@pytest.mark.parametrize("n", [0, 4])
def test_mvn_rejects_invalid_covariance_before_drawing(n):
    rng = rp.Rng()
    ref = rng.duplicate()
    out = np.full((n, 2), -7.0)
    for i, j, value, message in [(0, 1, 1e-15, "symmetric"), (0, 1, np.nan, "finite"),
                                  (1, 0, np.inf, "finite"), (1, 1, -np.inf, "finite")]:
        sigma = np.eye(2)
        sigma[i, j] = value
        with pytest.raises(ValueError, match=message):
            rng.mvn(Sigma=sigma, out=out)
        assert np.all(out == -7.0)
    assert rng.raw(8) == ref.raw(8)


def test_mvn_bitexact_reference():
    # C 'N' reference with nonzero mean from tests/TestBitexact.c.
    L = np.array([[1, 0, 0], [float.fromhex("0x1.ffffffcp-1"), 1, 0],
                  [-0.5, 0.25, 2]])
    expected = np.array([
        [0x3FF71A10CB981F00, 0xC005828B38C2248E, 0xBFF180D93FDDACDE],
        [0xBFFC32947FF69B90, 0xC0110BBD1899F65D, 0x3FFDA7E1E80C15F6],
        [0x3FF70E2F647B9C42, 0xC008E2B367AB1B9A, 0xBF9C4DE2B18A72C0],
        [0x3FF95DFEF13CF9DA, 0xBFDAC6B1CC08DB0C, 0xBFD2F03D316345F4],
    ], dtype=np.uint64)
    rng = rp.Rng("x256++", bitexact=True)
    rng.seed(123)
    samples = rng.mvn(4, L @ L.T, mu=[0.5, -2, 1.25])
    assert samples.flags.c_contiguous
    np.testing.assert_array_equal(samples.view(np.uint64), expected)
    assert rng.raw(8) == bytes.fromhex("75 34 a5 50 8d 55 b1 25")


def test_mvn_empty_and_single_draw():
    rng = rp.Rng("x256++", bitexact=True)
    rng.seed(123)
    ref = rng.duplicate()
    sigma = np.eye(2)
    assert rng.mvn(0, sigma).shape == (0, 2)
    samples = rng.mvn(Sigma=sigma)
    assert samples.shape == (1, 2)
    assert samples.flags.c_contiguous
    np.testing.assert_array_equal(samples, [[ref.normal(), ref.normal()]])


def test_mvn_bitexact_singular():
    # Pivoting recovers these two factor columns. The second coordinate
    # detects a fused multiply-add even when the RNG advances identically.
    L = np.array([[0, 0], [0.75, 0.625], [2, 0], [0, 1]])
    n = 31
    rng = rp.Rng("x256++simd", bitexact=True)
    rng.seed(123)
    ref = rng.duplicate()
    z1, z2 = ref.normal(2*n).reshape(2, n)
    expected = np.column_stack((np.zeros(n), 0.75*z1 + 0.625*z2, 2*z1, z2))
    samples = rng.mvn(n, L @ L.T)
    np.testing.assert_array_equal(samples.view(np.uint64), expected.view(np.uint64))
    assert rng.raw(8) == ref.raw(8)


@pytest.mark.parametrize("bitexact", [False, True])
def test_mvn_out_overlaps_mean(bitexact):
    rng = rp.Rng("x256++", bitexact=bitexact)
    rng.seed(123)
    ref = rng.duplicate()
    out = np.empty((35, 3))
    out[0] = [0.5, -2, 1.25]
    sigma = np.array([[2, 0.25, 0], [0.25, 1, -0.5], [0, -0.5, 2]])
    expected = ref.mvn(len(out), sigma, mu=out[0].copy())
    assert rng.mvn(Sigma=sigma, mu=out[0], out=out) is out
    np.testing.assert_array_equal(out.view(np.uint64), expected.view(np.uint64))
    assert rng.raw(8) == ref.raw(8)


def test_mvn_unaligned_output():
    rng = rp.Rng("x256++", bitexact=True)
    rng.seed(123)
    ref = rng.duplicate()
    storage = bytearray(1 + 8*7*2)
    out = np.ndarray((7, 2), dtype=np.float64, buffer=storage, offset=1)
    assert not out.flags.aligned
    sigma = [[2, 0.25], [0.25, 1]]
    assert rng.mvn(Sigma=sigma, out=out) is out
    np.testing.assert_array_equal(out.view(np.uint64), ref.mvn(7, sigma).view(np.uint64))


@pytest.mark.parametrize("dtype", [None, np.float32, np.float64])
@pytest.mark.parametrize("name,kwargs", [
    ("unif", {}), ("normal", {}), ("gamma", {"shape": 2}),
    ("exp", {}), ("lognormal", {}), ("beta", {"a": 2, "b": 3}),
    ("chi2", {"nu": 3}), ("t", {"nu": 3}), ("f", {"nu1": 2, "nu2": 3}),
    ("gumbel", {}), ("pareto", {"xm": 1, "alpha": 2}),
    ("weibull", {"shape": 2}), ("skew_normal", {"alpha": 2}),
])
def test_continuous_scalar_and_short_batches(dtype, name, kwargs):
    r = rp.Rng(bitexact=True)
    r.seed(123)
    other = r.duplicate()
    draw = getattr(r, name)
    fill = getattr(other, name)
    value = draw(dtype=dtype, **kwargs)
    assert type(value) is np.dtype(dtype).type
    assert value.tobytes() == fill(1, dtype=dtype, **kwargs).tobytes()
    for n in (0, 128, 129):
        out = np.empty(n, dtype=dtype)
        assert fill(out=out, **kwargs) is out
        assert draw(n, dtype=dtype, **kwargs).tobytes() == out.tobytes()
    assert r.serialize() == other.serialize()
