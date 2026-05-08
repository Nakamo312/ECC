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
