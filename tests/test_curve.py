import pytest
import ecc


def test_curve_creation():
    E = ecc.Curve(17, 2, 2)

    assert E.p == 17
    assert E.a == 2
    assert E.b == 2


def test_curve_repr():
    E = ecc.Curve(17, 2, 2)

    assert repr(E) == "Curve(p=17, a=2, b=2)"


def test_singular_curve_rejected():
    with pytest.raises(ValueError):
        ecc.Curve(17, 0, 0)


def test_negative_coefficients_are_reduced_mod_p():
    E = ecc.Curve(17, -1, -2)

    assert E.a == 16
    assert E.b == 15

def test_is_on_curve_true():
    E = ecc.Curve(17, 2, 2)

    assert E.is_on_curve(5, 1)


def test_is_on_curve_false():
    E = ecc.Curve(17, 2, 2)

    assert not E.is_on_curve(5, 2)


def test_is_on_curve_reduces_coordinates():
    E = ecc.Curve(17, 2, 2)

    assert E.is_on_curve(5 + 17, 1 + 17)

def test_curve_point_creation():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)

    assert P.x == 5
    assert P.y == 1
    assert P.curve is E


def test_curve_point_rejects_invalid_point():
    E = ecc.Curve(17, 2, 2)

    with pytest.raises(ValueError):
        E.point(5, 2)


def test_curve_point_reduces_coordinates():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5 + 17, 1 + 17)

    assert P.x == 5
    assert P.y == 1

def test_point_repr():
    E = ecc.Curve(17, 2, 2)
    P = E.point(5, 1)

    assert repr(P) == "Point(x=5, y=1)"


def test_infinity_point():
    E = ecc.Curve(17, 2, 2)
    O = E.infinity()

    assert O.x is None
    assert O.y is None
    assert O.curve is E
    assert repr(O) == "Point(infinity)"

def test_point_negative():
    E = ecc.Curve(17, 2, 2)
    P = E.point(5, 1)

    Q = -P

    assert Q.x == 5
    assert Q.y == 16
    assert Q.curve is E


def test_infinity_negative():
    E = ecc.Curve(17, 2, 2)
    O = E.infinity()

    assert (-O).x is None
    assert (-O).y is None
    assert (-O).curve is E

def test_point_addition_regular():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)
    Q = E.point(6, 3)

    R = P + Q

    assert R.x == 10
    assert R.y == 6


def test_point_doubling():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)

    R = P + P

    assert R.x == 6
    assert R.y == 3


def test_point_add_inverse_is_infinity():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)

    R = P + (-P)

    assert R.x is None
    assert R.y is None


def test_point_add_infinity():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)
    O = E.infinity()

    assert (P + O).x == P.x
    assert (P + O).y == P.y
    assert (O + P).x == P.x
    assert (O + P).y == P.y


def test_composite_modulus_rejected():
    with pytest.raises(ValueError):
        ecc.Curve(15, 2, 2)


def test_curve_rejects_non_integer_coefficients():
    with pytest.raises(TypeError):
        ecc.Curve("not-an-int", 2, 2)


def test_point_equality_uses_affine_coordinates():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)
    Q = E.point(5 + 17, 1 + 17)
    R = E.point(6, 3)

    assert P == Q
    assert P != R
    assert E.infinity() == E.infinity()


def test_points_on_different_curves_are_not_equal():
    E1 = ecc.Curve(17, 2, 2)
    E2 = ecc.Curve(17, 2, 2)

    assert E1.point(5, 1) != E2.point(5, 1)


def test_doubling_point_with_y_zero_returns_infinity():
    E = ecc.Curve(17, 0, 1)
    P = E.point(16, 0)

    R = P + P

    assert R.x is None
    assert R.y is None


def test_scalar_multiplication_binary_operator():
    E = ecc.Curve(17, 2, 2)
    P = E.point(5, 1)
    O = E.infinity()

    assert P * 0 == O
    assert P * 1 == P
    assert P * 2 == E.point(6, 3)
    assert P * 3 == E.point(10, 6)
    assert 3 * P == E.point(10, 6)
    assert P ** 3 == E.point(10, 6)
    assert P * -1 == -P


def test_scalar_multiplication_rejects_non_integer_scalar():
    E = ecc.Curve(17, 2, 2)
    P = E.point(5, 1)

    with pytest.raises(TypeError):
        P * "3"


def test_mul_binary_matches_repeated_addition():
    E = ecc.Curve(17, 2, 2)
    P = E.point(5, 1)

    R = E.infinity()
    for _ in range(7):
        R = R + P

    assert P.mul_binary(7) == R


def test_ternary_digits_are_little_endian():
    assert ecc.ternary_digits(0) == [0]
    assert ecc.ternary_digits(1) == [1]
    assert ecc.ternary_digits(2) == [2]
    assert ecc.ternary_digits(3) == [0, 1]
    assert ecc.ternary_digits(42) == [0, 2, 1, 1]


def test_ternary_digits_reject_negative_input():
    with pytest.raises(ValueError):
        ecc.ternary_digits(-1)


def test_ternary_multiplication_matches_binary_multiplication():
    E = ecc.Curve(17, 2, 2)
    P = E.point(5, 1)

    for n in range(-10, 11):
        assert P.mul_ternary(n) == P.mul_binary(n)


def test_find_point_returns_point_on_curve():
    E = ecc.Curve(17, 2, 2)

    P = E.find_point()

    assert P.curve is E
    assert E.is_on_curve(P.x, P.y)


def test_find_point_accepts_start_coordinate():
    E = ecc.Curve(17, 2, 2)

    P = E.find_point(start=5)

    assert P == E.point(5, 1) or P == E.point(5, 16)


def test_order_matches_naive_count_on_small_curve():
    E = ecc.Curve(17, 2, 2)

    assert E.order() == E._order_naive()
    assert E.order() == 19


def test_order_shanks_mestre_known_example():
    E = ecc.Curve(163, 5, 3)

    assert E.order() == 180


def test_order_annihilates_sample_point():
    E = ecc.Curve(17, 2, 2)
    P = E.find_point()

    R = P * E.order()

    assert R.x is None
    assert R.y is None


def test_secp256k1_doubling_known_value():
    p = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFC2F
    E = ecc.Curve(p, 0, 7)
    G = E.point(
        0x79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798,
        0x483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8,
    )

    G2 = G + G

    assert G2.x == 0xC6047F9441ED7D6D3045406E95C07CD85C778E4B8CEF3CA7ABAC09B95C709EE5
    assert G2.y == 0x1AE168FEA63DC339A3C58419466CEAEEF7F632653266D0E1236431A950CFE52A


def test_secp256k1_binary_and_ternary_scalar_multiplication_match():
    p = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFC2F
    E = ecc.Curve(p, 0, 7)
    G = E.point(
        0x79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798,
        0x483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8,
    )
    n = 0xA54FF53A5F1D36F1A5C2E421E0C5C81F7A83F3C4E7D2A187A46B62D90E1B7A35

    assert G.mul_binary(n) == G.mul_ternary(n)
