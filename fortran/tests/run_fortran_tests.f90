module testutil
  use, intrinsic :: ieee_arithmetic, only: ieee_is_nan, ieee_is_finite
  implicit none
  private
  public :: fail, assert, approx_equal, approx_equal_d


contains
  subroutine fail(msg)
    character(len=*), intent(in) :: msg
    write(*,'(A)') "FAIL: "//trim(msg)
    stop 1
  end subroutine fail

  subroutine assert(cond, msg)
    logical, intent(in) :: cond
    character(len=*), intent(in) :: msg
    if (.not. cond) call fail(msg)
  end subroutine assert

  pure elemental logical function approx_equal(x, y) result(ok)
    real, intent(in) :: x, y
    ok = abs(x - y) <= epsilon(x)*max(1.0, abs(x), abs(y))
  end function approx_equal

  pure elemental logical function approx_equal_d(x, y) result(ok)
    double precision, intent(in) :: x, y
    ok = abs(x - y) <= epsilon(x)*max(1.0d0, abs(x), abs(y))
  end function approx_equal_d
end module testutil

program test_randompack_fortran
use, intrinsic :: iso_c_binding, only: c_int32_t, c_int64_t, c_int8_t
use, intrinsic :: ieee_arithmetic, only: ieee_is_finite, ieee_set_flag, ieee_underflow
  use randompack
  use testutil
  implicit none
  type(randompack_rng) :: r1, r2, r3
  type(randompack_rng) :: s1, s2
  type(randompack_rng) :: p1, p2
  character(len=:), allocatable :: names(:), desc(:)
  character(len=:), allocatable :: engine
  logical :: has_pcg, has_x, has_philox, has_squares, has_chacha
  double precision :: x(100), y(100), z(100)
  double precision :: a(7,11)
  double precision :: Sigma2(2,2), mu2(2), Xmvn(20,2), Ymvn(20,2), Zmvn(2,20)
  double precision :: Wmvn(2,20)
  double precision :: xe(1), xn(1), xl(1)
  double precision :: xe1(1), xn1(1), xl1(1)
  real :: xf(100)
  real :: af(7,11)
  integer(c_int32_t) :: iv(50), im(6,9)
  integer(c_int32_t) :: perm32(10), samp32(4)
  integer(c_int64_t) :: iv64(50)
  integer(c_int64_t) :: perm64(10), samp64(4)
  integer(c_int64_t) :: inc_pcg(2)
  integer(c_int32_t) :: nonce_chacha(3)
  integer(c_int8_t), allocatable :: bytes(:)

  call engines(names, desc)
  call assert(size(names) == size(desc), "engines: names/desc size mismatch")
  call assert(size(names) > 0, "engines: empty engine list")

  has_pcg = has_name(names, "pcg64")
  has_x = has_name(names, "x256++simd")
  has_philox = has_name(names, "philox")
  has_squares = has_name(names, "squares")
  has_chacha = has_name(names, "chacha20")

  if (has_pcg) then
    engine = "pcg64"
  else if (has_x) then
    engine = "x256++simd"
  else
    engine = names(1)
  end if
  nonce_chacha = [7_c_int32_t, 11_c_int32_t, 13_c_int32_t]
  Sigma2 = reshape([1d0, 0.3d0, 0.3d0, 2d0], [2,2])
  mu2 = [1d0, 2d0]

  write(*,'(A)') "Using engine: "//engine

  !------------------------------------------------------------
  ! Smoke: create + seed + unif vec/mat
  call r1%create(engine)
  call r1%seed(123)
  call r1%unif(x)
  call assert(all(0 <= x .and. x < 1 .and. ieee_is_finite(x)), "unif")
  call r1%unif(a)
  call assert(all(0 <= a .and. a < 1 .and. ieee_is_finite(a)), "unif")

  ! unif(a,b) vec/mat
  call r1%seed(123)
  call r1%unif(x, -1d0, 2d0)
  call assert(all(-1 <= x .and. x <= 2 .and. ieee_is_finite(x)), "unif")
  call r1%unif(a, -3d0, -2d0)
  call assert(all(-3 <= a .and. a <= -2 .and. ieee_is_finite(a)), "unif")

  ! normal vec/mat
  call r1%seed(123)
  call r1%normal(x)
  call assert(all(ieee_is_finite(x)), "normal")
  call r1%normal(a, 2d0, 3d0)
  call assert(all(ieee_is_finite(a)), "normal")

  ! unif/normal vec/mat (float)
  call r1%seed(123)
  call r1%unif(xf)
  call assert(all(0 <= xf .and. xf < 1 .and. ieee_is_finite(xf)), "unif")
  call r1%unif(af)
  call assert(all(0 <= af .and. af < 1 .and. ieee_is_finite(af)), "unif")
  call r1%unif(xf, -1., 2.)
  call assert(all(-1 <= xf .and. xf <= 2 .and. ieee_is_finite(xf)), "uniff")
  call r1%unif(af, -3., -2.)
  call assert(all(-3 <= af .and. af <= -2 .and. ieee_is_finite(af)), "uniff")
  call r1%normal(xf, 0., 1.)
  call assert(all(ieee_is_finite(xf)), "normalf")
  call r1%normal(af, 2., 3.)
  call assert(all(ieee_is_finite(af)), "normalf")

  ! beta vec/mat (bounds [0,1])
  call r1%seed(123)
  call r1%beta(x, 2d0, 3d0)
  call assert(all(0 <= x .and. x <= 1 .and. ieee_is_finite(x)), "beta")
  call r1%beta(a, 2d0, 3d0)
  call assert(all(0 <= a .and. a <= 1 .and. ieee_is_finite(a)), "beta")

  ! other continuous vec
  call r1%seed(123)
  call r1%lognormal(x, 0d0, 1d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "lognormal")
  call r1%exp(x, 1d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "exp")
  call r1%gamma(x, 2d0, 1d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "gamma")
  call r1%chi2(x, 5d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "chi2")
  call r1%t(x, 5d0)
  call assert(all(ieee_is_finite(x)), "t")
  call r1%f(x, 5d0, 7d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "f")
  call r1%gumbel(x, 0d0, 1d0)
  call assert(all(ieee_is_finite(x)), "gumbel")
  call r1%pareto(x, 1d0, 2d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "pareto")
  call r1%weibull(x, 2d0, 1d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "weibull")
  call r1%skew_normal(x, 0d0, 1d0, 2d0)
  call assert(all(ieee_is_finite(x)), "skew_normal")

  ! defaults for distributions with optional parameters
  call r1%seed(123)
  call r1%exp(x)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "exp default")
  call r1%lognormal(x)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "lognormal default")
  call r1%gamma(x, 2d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "gamma default scale")
  call r1%gumbel(x)
  call assert(all(ieee_is_finite(x)), "gumbel default")
  call r1%weibull(x, 2d0)
  call assert(all(x >= 0 .and. ieee_is_finite(x)), "weibull default scale")
  call r1%skew_normal(x, alpha=2d0)
  call assert(all(ieee_is_finite(x)), "skew_normal default")
  call r1%seed(42)
  call r1%exp(xe)
  call r1%normal(xn)
  call r1%lognormal(xl)
  call r1%seed(42)
  call r1%exp(xe1, 1d0)
  call r1%normal(xn1, 0d0, 1d0)
  call r1%lognormal(xl1, 0d0, 1d0)
  call assert(approx_equal_d(xe(1), xe1(1)), "exp default matches explicit")
  call assert(approx_equal_d(xn(1), xn1(1)), "normal default matches explicit")
  call assert(approx_equal_d(xl(1), xl1(1)), "lognormal default matches explicit")

  ! other continuous vec (float)
  call r1%seed(123)
  call r1%lognormal(xf, 0., 1.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "lognormalf")
  call r1%exp(xf, 1.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "expf")
  call r1%gamma(xf, 2., 1.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "gammaf")
  call r1%chi2(xf, 5.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "chi2f")
  call r1%t(xf, 5.)
  call assert(all(ieee_is_finite(xf)), "tf")
  call r1%f(xf, 5., 7.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "ff")
  call r1%gumbel(xf, 0., 1.)
  call assert(all(ieee_is_finite(xf)), "gumbelf")
  call r1%pareto(xf, 1., 2.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "paretof")
  call r1%weibull(xf, 2., 1.)
  call assert(all(xf >= 0 .and. ieee_is_finite(xf)), "weibullf")
  call r1%skew_normal(xf, 0., 1., 2.)
  call assert(all(ieee_is_finite(xf)), "skew_normalf")

  ! int vec/mat
  call r1%seed(123)
  call r1%int(iv, -2, 3)
  call assert(all(-2 <= iv .and. iv <= 3), "int32")
  call r1%int(im, -4, -1)
  call assert(all(-4 <= im .and. im <= -1), "int32")
  call r1%int(iv64, -2, 3)
  call assert(all(-2 <= iv64 .and. iv64 <= 3), "int64")
  call r1%int(iv64, 1, 9)
  call assert(all(1 <= iv64 .and. iv64 <= 9), "int64 bounds32")

  ! perm/sample vec
  call r1%seed(123)
  call r1%perm(perm32)
  call assert(is_perm32(perm32), "perm32")
  call r1%perm(perm64)
  call assert(is_perm64(perm64), "perm64")
  call r1%sample(samp32, 7)
  call assert(is_sample32(samp32, 7), "sample32")
  call r1%sample(samp64, 7)
  call assert(is_sample64(samp64, 7_c_int64_t), "sample64")

  ! mvn
  call r1%seed(123)
  call r1%mvn(Xmvn, Sigma2)
  call assert(all(ieee_is_finite(Xmvn)), "mvn")
  call r1%seed(123)
  call r1%mvn(Ymvn, Sigma2)
  call assert(all(approx_equal_d(Xmvn, Ymvn)), "mvn determinism")
  call r1%mvn(Ymvn, Sigma2, mu2)
  call assert(all(ieee_is_finite(Ymvn)), "mvn mu")
  call r1%seed(123)
  call r1%mvn(Zmvn, Sigma2, trans='T')
  call assert(all(ieee_is_finite(Zmvn)), "mvn transpose")
  call r1%seed(123)
  call r1%mvn(Wmvn, Sigma2, trans='T')
  call assert(all(approx_equal_d(Zmvn, Wmvn)), "mvn transpose determinism")
  call test_mvn_order(1)
  call test_mvn_order(1003)
  call test_mvn_bitexact()
  call test_mvn_rank_two()

  !------------------------------------------------------------
  ! Determinism: seed resets stream
  call r1%seed(777)
  call r1%unif(x)
  call r1%seed(777)
  call r1%unif(y)
  call assert(size(x) == size(y) .and. all(approx_equal_d(x, y)), "seed determinism")

  call r1%seed(778)
  call r1%unif(z)
  call assert(size(x) == size(z) .and. .not. all(approx_equal_d(x, z)), &
    "different seed differs")

  !------------------------------------------------------------
  ! Jump: advance stream (xor-family only)
  if (has_x) then
    call r2%create("x256++simd")
    call r3%create("x256++simd")
    call r2%seed(123)
    call r3%seed(123)
    call r3%jump(128)
    call r2%unif(xe)
    call r3%unif(xn)
    call assert(.not. approx_equal_d(xe(1), xn(1)), "jump advances stream")
    call r2%free()
    call r3%free()
  end if

  !------------------------------------------------------------
  ! Duplicate: identical then diverge
  call r1%seed(999)
  call r1%duplicate(r2)
  call r1%unif(x)
  call r2%unif(y)
  call assert(size(x) == size(y) .and. all(approx_equal_d(x, y)), &
    "duplicate initial match")
  call r1%unif(z)    ! advance only r1
  call r1%unif(x)
  call r2%unif(y)
  call assert(size(x) == size(y) .and. .not. all(approx_equal_d(x, y)), &
    "duplicate independence")

  !------------------------------------------------------------
  ! Serialize/deserialize: restore state exactly
  call r1%seed(555)
  call r1%unif(x)
  call r1%serialize(bytes)
  call r1%unif(y)
  call r3%create(engine)
  call r3%deserialize(bytes)
  call r3%unif(z)
  call assert(size(y) == size(z) .and. all(approx_equal_d(y, z)), &
    "deserialize restores state")

  !------------------------------------------------------------
  ! Optional: squares_set_key repeatability
  if (has_squares) then
    call s1%create("squares")
    call s2%create("squares")
    call s1%set_state([3_c_int64_t, 0_c_int64_t])
    call s1%squares_set_key(4)
    call s2%set_state([3_c_int64_t, 0_c_int64_t])
    call s2%squares_set_key(4)
    call s1%unif(x)
    call s2%unif(y)
    call assert(size(x) == size(y) .and. all(approx_equal_d(x, y)), &
      "squares_set_key repeatability")
    call s1%free()
    call s2%free()
  end if

  !------------------------------------------------------------
  ! Optional: chacha_set_nonce repeatability
  if (has_chacha) then
    call s1%create("chacha20")
    call s2%create("chacha20")
    call s1%seed(123)
    call s2%seed(123)
    call s1%chacha_set_nonce(nonce_chacha)
    call s2%chacha_set_nonce(nonce_chacha)
    call s1%unif(x)
    call s2%unif(y)
    call assert(size(x) == size(y) .and. all(approx_equal_d(x, y)), &
      "chacha_set_nonce repeatability")
    call s1%free()
    call s2%free()
  end if

  ! Optional: philox_set_key repeatability
  if (has_philox) then
    call p1%create("philox")
    call p2%create("philox")
    call p1%set_state([1_c_int64_t, 2_c_int64_t, 3_c_int64_t, 4_c_int64_t, &
      0_c_int64_t, 0_c_int64_t])
    call p1%philox_set_key([5_c_int64_t, 6_c_int64_t])
    call p2%set_state([1_c_int64_t, 2_c_int64_t, 3_c_int64_t, 4_c_int64_t, &
      0_c_int64_t, 0_c_int64_t])
    call p2%philox_set_key([5_c_int64_t, 6_c_int64_t])
    call p1%unif(x)
    call p2%unif(y)
    call assert(size(x) == size(y) .and. all(approx_equal_d(x, y)), &
      "philox_set_key repeatability")
    call p1%free()
    call p2%free()
  end if

  if (has_pcg) then
    call p1%create("pcg64")
    call p2%create("pcg64")
    call p1%set_state([1_c_int64_t, 0_c_int64_t, 3_c_int64_t, 0_c_int64_t])
    call p2%set_state([1_c_int64_t, 0_c_int64_t, 3_c_int64_t, 0_c_int64_t])
    call p1%advance(17_c_int64_t)
    call p2%advance([17_c_int64_t, 0_c_int64_t])
    call p1%unif(xe)
    call p2%unif(xn)
    call assert(all(approx_equal_d(xe, xn)), "advance scalar/vector")
    call p2%free()
    call p1%set_state([1_c_int64_t, 0_c_int64_t, 1_c_int64_t, 0_c_int64_t])
    inc_pcg = [3_c_int64_t, 5_c_int64_t]
    call p1%pcg64_set_inc(inc_pcg)
    call p1%unif(xe)
    call assert(all(0 <= xe .and. xe < 1 .and. ieee_is_finite(xe)), &
      "pcg64_set_inc")
    call p1%free()
  end if

  call p1%create("sfc64")
  call p2%create("sfc64")
  call p1%set_state([1_c_int64_t, 2_c_int64_t, 3_c_int64_t, 17_c_int64_t])
  call p2%set_state([1_c_int64_t, 2_c_int64_t, 3_c_int64_t, 17_c_int64_t])
  call p1%sfc64_set_abc([7_c_int64_t, 11_c_int64_t, 13_c_int64_t])
  call p2%sfc64_set_abc([7_c_int64_t, 11_c_int64_t, 13_c_int64_t])
  call p1%unif(x)
  call p2%unif(y)
  call assert(size(x) == size(y) .and. all(approx_equal_d(x, y)), &
    "sfc64_set_abc repeatability")
  call p1%free()
  call p2%free()

  call r1%free()
  call r2%free()
  call r3%free()

  call ieee_set_flag(ieee_underflow, .false.)
  write(*,'(A)') "OK: Fortran randompack tests passed."

contains

  subroutine test_mvn_order(n)
    integer, intent(in) :: n
    double precision, parameter :: identity(2,2) = reshape([1d0, 0d0, 0d0, 1d0], [2, 2])
    type(randompack_rng) :: rng, ref
    double precision :: x(n,2), expected(n,2)
    integer(c_int64_t) :: tail(1), ref_tail(1)
    integer :: mode
    do mode = 0, 1
      call rng%create("x256++simd", bitexact=(mode == 1))
      call rng%seed(123)
      call rng%duplicate(ref)
      call ref%normal(expected(:,1))
      call ref%normal(expected(:,2))
      call rng%mvn(x, identity)
      call assert(all(transfer(x, tail) == transfer(expected, tail)), "mvn column draw order")
      call rng%raw(tail)
      call ref%raw(ref_tail)
      call assert(all(tail == ref_tail), "mvn column draw order: subsequent word")
    end do
  end subroutine

  subroutine test_mvn_bitexact()
    integer, parameter :: k = c_int64_t
    ! C references with nonzero mean from tests/TestBitexact.c, one sample per line.
    integer(k), parameter :: expected_n(12) = [ &
      int(z'3ff71a10cb981f00',k), int(z'c005828b38c2248e',k), int(z'bff180d93fddacde',k), &
      int(z'bffc32947ff69b90',k), int(z'c0110bbd1899f65d',k), int(z'3ffda7e1e80c15f6',k), &
      int(z'3ff70e2f647b9c42',k), int(z'c008e2b367ab1b9a',k), int(z'bf9c4de2b18a72c0',k), &
      int(z'3ff95dfef13cf9da',k), int(z'bfdac6b1cc08db0c',k), int(z'bfd2f03d316345f4',k)]
    integer(k), parameter :: expected_t(12) = [ &
      int(z'3ff71a10cb981f00',k), int(z'c00a8c41db20df54',k), int(z'4000c158a196c110',k), &
      int(z'3ff95dfef13cf9da',k), int(z'c00460942613f604',k), int(z'3fd341dbaa9062a8',k), &
      int(z'bff8d39631f00d8a',k), int(z'c00c71a0c7f485c2',k), int(z'3fedf3b26a5fad70',k), &
      int(z'3fce36be873ab12c',k), int(z'c00349e2aa4bd87c',k), int(z'3fcbe63e96aa8c20',k)]
    integer(k), parameter :: expected_tail = int(z'25b1558d50a53475',k)
    double precision, parameter :: a = 1d0 - 2d0**(-27), mu(3) = [0.5d0, -2d0, 1.25d0]
    double precision, parameter :: L(3,3) = reshape( &
      [1d0, a, -0.5d0, 0d0, 1d0, 0.25d0, 0d0, 0d0, 2d0], [3, 3])
    type(randompack_rng) :: rng
    double precision :: sigma(3,3), x(4,3), xt(3,4), storage(8,3), empty(0,3), empty_t(3,0)
    double precision :: sig_storage(6,3), mu_storage(6)
    integer(k) :: tail(1)
    sigma = matmul(L, transpose(L))
    call rng%create("x256++", bitexact=.true.)
    call rng%seed(123)
    call rng%mvn(empty, sigma, mu)
    call rng%mvn(empty_t, sigma, mu, trans='T')
    call rng%mvn(x, sigma, mu)
    call assert(all(transfer(transpose(x), tail) == expected_n), "bit-exact mvn N")
    call rng%raw(tail)
    call assert(tail(1) == expected_tail, "bit-exact mvn N: subsequent word")
    call rng%seed(123)
    storage = -999
    sig_storage = -999
    mu_storage = -999
    sig_storage(1::2,:) = sigma
    mu_storage(1::2) = mu
    call rng%mvn(storage(1::2,:), sig_storage(1::2,:), mu_storage(1::2))
    call assert(all(transfer(storage(1::2,:), tail) == transfer(x, tail)), "mvn array section: samples")
    call assert(all(transfer(storage(2::2,:), tail) == transfer(-999d0, 0_k)), "mvn array section: untouched rows")
    call rng%seed(123)
    call rng%mvn(xt, sigma, mu, trans='T')
    call assert(all(transfer(xt, tail) == expected_t), "bit-exact mvn T")
    call rng%raw(tail)
    call assert(tail(1) == expected_tail, "bit-exact mvn T: subsequent word")
  end subroutine

  subroutine test_mvn_rank_two()
    integer, parameter :: n = 31
    double precision, parameter :: L(4,2) = reshape( &
      [0d0, 0.75d0, 2d0, 0d0, 0d0, 0.625d0, 0d0, 1d0], [4, 2])
    type(randompack_rng) :: rng, ref
    double precision :: z(n,2), x(n,4), expected(n,4)
    ! Store both rounded products so the compiler cannot fuse the multiply and add.
    double precision, volatile :: products(n,2)
    integer(c_int64_t) :: tail(1), ref_tail(1)
    call rng%create("x256++simd", bitexact=.true.)
    call rng%seed(123)
    call rng%duplicate(ref)
    call ref%normal(z)
    products(:,1) = 0.75d0*z(:,1)
    products(:,2) = 0.625d0*z(:,2)
    expected(:,1) = 0
    expected(:,2) = products(:,1) + products(:,2)
    expected(:,3) = 2*z(:,1)
    expected(:,4) = z(:,2)
    call rng%mvn(x, matmul(L, transpose(L)))
    call assert(all(transfer(x, tail) == transfer(expected, tail)), "bit-exact mvn rank two")
    call rng%raw(tail)
    call ref%raw(ref_tail)
    call assert(all(tail == ref_tail), "bit-exact mvn rank two: subsequent word")
  end subroutine

  logical function is_perm32(x)
    integer(c_int32_t), intent(in) :: x(:)
    logical, allocatable :: seen(:)
    integer :: i, v, n
    n = size(x)
    allocate(seen(n))
    seen = .false.
    is_perm32 = .true.
    do i = 1, n
      v = int(x(i))
      if (v < 1 .or. v > n .or. seen(v)) then
        is_perm32 = .false.
        exit
      end if
      seen(v) = .true.
    end do
  end function

  logical function is_perm64(x)
    integer(c_int64_t), intent(in) :: x(:)
    logical, allocatable :: seen(:)
    integer :: i, v, n
    n = size(x)
    allocate(seen(n))
    seen = .false.
    is_perm64 = .true.
    do i = 1, n
      v = int(x(i))
      if (v < 1 .or. v > n .or. seen(v)) then
        is_perm64 = .false.
        exit
      end if
      seen(v) = .true.
    end do
  end function

  logical function is_sample32(x, n)
    integer(c_int32_t), intent(in) :: x(:)
    integer(c_int32_t), intent(in) :: n
    logical, allocatable :: seen(:)
    integer :: i, v, n1
    n1 = int(n)
    allocate(seen(n1))
    seen = .false.
    is_sample32 = .true.
    do i = 1, size(x)
      v = int(x(i))
      if (v < 1 .or. v > n1 .or. seen(v)) then
        is_sample32 = .false.
        exit
      end if
      seen(v) = .true.
    end do
  end function

  logical function is_sample64(x, n)
    integer(c_int64_t), intent(in) :: x(:)
    integer(c_int64_t), intent(in) :: n
    logical, allocatable :: seen(:)
    integer :: i, v, n1
    n1 = int(n)
    allocate(seen(n1))
    seen = .false.
    is_sample64 = .true.
    do i = 1, size(x)
      v = int(x(i))
      if (v < 1 .or. v > n1 .or. seen(v)) then
        is_sample64 = .false.
        exit
      end if
      seen(v) = .true.
    end do
  end function

  logical function has_name(names, target)
    character(len=:), allocatable, intent(in) :: names(:)
    character(len=*), intent(in) :: target
    integer :: i
    has_name = .false.
    do i = 1, size(names)
      if (trim(names(i)) == target) then
        has_name = .true.
        return
      end if
    end do
  end function has_name

end program test_randompack_fortran
