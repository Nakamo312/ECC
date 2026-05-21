#include "ecc_point.h"
#include "ecc_convert.h"
#include "ecc_field.h"

static void Point_dealloc(PointObject *self);

static PyObject *Point_get_x(PointObject *self, void *closure);
static PyObject *Point_get_y(PointObject *self, void *closure);
static PyObject *Point_get_curve(PointObject *self, void *closure);

static PyObject *Point_repr(PointObject *self);
static PyObject *Point_richcompare(PyObject *left, PyObject *right, int op);

static PyObject *Point_negative(PyObject *self);
static PyObject *Point_add(PyObject *left, PyObject *right);
static PyObject *Point_multiply(PyObject *left, PyObject *right);
static PyObject *Point_power(PyObject *base, PyObject *exp, PyObject *mod);

static PyObject *Point_mul_binary(PointObject *self, PyObject *args);
static PyObject *Point_mul_ternary(PointObject *self, PyObject *args);

static PyNumberMethods Point_as_number;

static PyGetSetDef Point_getset[];
static PyMethodDef Point_methods[];

PyTypeObject PointType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "ecc.Point",
    .tp_basicsize = sizeof(PointObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_doc = "Point on elliptic curve over Fp",
    .tp_dealloc = (destructor)Point_dealloc,
    .tp_repr = (reprfunc)Point_repr,
    .tp_richcompare = Point_richcompare,
    .tp_as_number = &Point_as_number,
    .tp_getset = Point_getset,
    .tp_methods = Point_methods,
};

int ecc_point_register(PyObject *module) {
    if (PyType_Ready(&PointType) < 0) {
        return -1;
    }

    Py_INCREF(&PointType);

    if (PyModule_AddObject(module, "Point", (PyObject *)&PointType) < 0) {
        Py_DECREF(&PointType);
        return -1;
    }

    return 0;
}

static PointObject *point_infinity(CurveObject *curve) {
    return ecc_point_new(curve, curve->p, curve->p, 1);
}

PointObject *ecc_point_new(CurveObject *curve, const mpz_t x, const mpz_t y, int infinity) {
    PointObject *point = PyObject_New(PointObject, &PointType);
    if (!point) {
        return NULL;
    }

    Py_INCREF(curve);
    point->curve = curve;

    mpz_inits(point->X, point->Y, point->Z, NULL);

    if (infinity) {
        mpz_set_ui(point->X, 0);
        mpz_set_ui(point->Y, 1);
        mpz_set_ui(point->Z, 0);
        point->infinity = 1;
    } else {
        ecc_field_mod(point->X, x, curve->p);
        ecc_field_mod(point->Y, y, curve->p);
        mpz_set_ui(point->Z, 1);
        point->infinity = 0;
    }

    return point;
}

PointObject *ecc_point_new_jacobian(
    CurveObject *curve,
    const mpz_t X,
    const mpz_t Y,
    const mpz_t Z,
    int infinity
) {
    PointObject *point = PyObject_New(PointObject, &PointType);
    if (!point) {
        return NULL;
    }

    Py_INCREF(curve);
    point->curve = curve;

    mpz_inits(point->X, point->Y, point->Z, NULL);

    if (infinity || mpz_sgn(Z) == 0) {
        mpz_set_ui(point->X, 0);
        mpz_set_ui(point->Y, 1);
        mpz_set_ui(point->Z, 0);
        point->infinity = 1;
    } else {
        ecc_field_mod(point->X, X, curve->p);
        ecc_field_mod(point->Y, Y, curve->p);
        ecc_field_mod(point->Z, Z, curve->p);
        point->infinity = 0;
    }

    return point;
}

static void Point_dealloc(PointObject *self) {
    Py_XDECREF(self->curve);
    mpz_clears(self->X, self->Y, self->Z, NULL);
    Py_TYPE(self)->tp_free((PyObject *)self);
}

int ecc_point_to_affine(PointObject *P, mpz_t x, mpz_t y) {
    if (P->infinity || mpz_sgn(P->Z) == 0) {
        return 0;
    }

    mpz_t z_inv, z2_inv, z3_inv;
    mpz_inits(z_inv, z2_inv, z3_inv, NULL);

    if (!ecc_field_inv(z_inv, P->Z, P->curve->p)) {
        mpz_clears(z_inv, z2_inv, z3_inv, NULL);
        PyErr_SetString(PyExc_ZeroDivisionError, "cannot convert point to affine coordinates");
        return -1;
    }

    mpz_mul(z2_inv, z_inv, z_inv);
    ecc_field_mod(z2_inv, z2_inv, P->curve->p);

    mpz_mul(z3_inv, z2_inv, z_inv);
    ecc_field_mod(z3_inv, z3_inv, P->curve->p);

    mpz_mul(x, P->X, z2_inv);
    ecc_field_mod(x, x, P->curve->p);

    mpz_mul(y, P->Y, z3_inv);
    ecc_field_mod(y, y, P->curve->p);

    mpz_clears(z_inv, z2_inv, z3_inv, NULL);
    return 1;
}

static PyObject *Point_get_x(PointObject *self, void *closure) {
    (void)closure;

    if (self->infinity) {
        Py_RETURN_NONE;
    }

    mpz_t x, y;
    mpz_inits(x, y, NULL);

    int ok = ecc_point_to_affine(self, x, y);
    if (ok < 0) {
        mpz_clears(x, y, NULL);
        return NULL;
    }

    PyObject *res = ecc_mpz_to_py(x);
    mpz_clears(x, y, NULL);
    return res;
}

static PyObject *Point_get_y(PointObject *self, void *closure) {
    (void)closure;

    if (self->infinity) {
        Py_RETURN_NONE;
    }

    mpz_t x, y;
    mpz_inits(x, y, NULL);

    int ok = ecc_point_to_affine(self, x, y);
    if (ok < 0) {
        mpz_clears(x, y, NULL);
        return NULL;
    }

    PyObject *res = ecc_mpz_to_py(y);
    mpz_clears(x, y, NULL);
    return res;
}

static PyObject *Point_get_curve(PointObject *self, void *closure) {
    (void)closure;

    Py_INCREF(self->curve);
    return (PyObject *)self->curve;
}

static PyGetSetDef Point_getset[] = {
    {"x", (getter)Point_get_x, NULL, "x coordinate", NULL},
    {"y", (getter)Point_get_y, NULL, "y coordinate", NULL},
    {"curve", (getter)Point_get_curve, NULL, "parent curve", NULL},
    {NULL}
};

static PyObject *Point_repr(PointObject *self) {
    if (self->infinity) {
        return PyUnicode_FromString("Point(infinity)");
    }

    PyObject *x = Point_get_x(self, NULL);
    PyObject *y = Point_get_y(self, NULL);

    if (!x || !y) {
        Py_XDECREF(x);
        Py_XDECREF(y);
        return NULL;
    }

    PyObject *res = PyUnicode_FromFormat("Point(x=%R, y=%R)", x, y);

    Py_DECREF(x);
    Py_DECREF(y);

    return res;
}

static int points_same_curve(PointObject *P, PointObject *Q) {
    return P->curve == Q->curve;
}

static PyObject *Point_richcompare(PyObject *left, PyObject *right, int op) {
    if (op != Py_EQ && op != Py_NE) {
        Py_RETURN_NOTIMPLEMENTED;
    }

    if (!PyObject_TypeCheck(left, &PointType) ||
        !PyObject_TypeCheck(right, &PointType)) {
        Py_RETURN_NOTIMPLEMENTED;
    }

    PointObject *P = (PointObject *)left;
    PointObject *Q = (PointObject *)right;

    int equal = 0;

    if (points_same_curve(P, Q)) {
        if (P->infinity && Q->infinity) {
            equal = 1;
        } else if (!P->infinity && !Q->infinity) {
            mpz_t px, py, qx, qy;
            mpz_inits(px, py, qx, qy, NULL);

            int p_ok = ecc_point_to_affine(P, px, py);
            int q_ok = ecc_point_to_affine(Q, qx, qy);

            if (p_ok < 0 || q_ok < 0) {
                mpz_clears(px, py, qx, qy, NULL);
                return NULL;
            }

            equal = mpz_cmp(px, qx) == 0 && mpz_cmp(py, qy) == 0;
            mpz_clears(px, py, qx, qy, NULL);
        }
    }

    if (op == Py_NE) {
        equal = !equal;
    }

    if (equal) {
        Py_RETURN_TRUE;
    }
    Py_RETURN_FALSE;
}

static PyObject *Point_negative(PyObject *self) {
    PointObject *P = (PointObject *)self;

    if (P->infinity) {
        return (PyObject *)point_infinity(P->curve);
    }

    mpz_t ny;
    mpz_init(ny);

    mpz_neg(ny, P->Y);
    ecc_field_mod(ny, ny, P->curve->p);

    PointObject *res = ecc_point_new_jacobian(P->curve, P->X, ny, P->Z, 0);
    mpz_clear(ny);

    return (PyObject *)res;
}

PointObject *ecc_point_double_raw(PointObject *P) {
    CurveObject *E = P->curve;

    if (P->infinity || mpz_sgn(P->Y) == 0) {
        return point_infinity(E);
    }

    mpz_t XX, YY, YYYY, ZZ, S, M, T, X3, Y3, Z3, tmp;
    mpz_inits(XX, YY, YYYY, ZZ, S, M, T, X3, Y3, Z3, tmp, NULL);

    mpz_mul(XX, P->X, P->X);
    ecc_field_mod(XX, XX, E->p);

    mpz_mul(YY, P->Y, P->Y);
    ecc_field_mod(YY, YY, E->p);

    mpz_mul(YYYY, YY, YY);
    ecc_field_mod(YYYY, YYYY, E->p);

    mpz_mul(ZZ, P->Z, P->Z);
    ecc_field_mod(ZZ, ZZ, E->p);

    mpz_add(S, P->X, YY);
    mpz_mul(S, S, S);
    mpz_sub(S, S, XX);
    mpz_sub(S, S, YYYY);
    mpz_mul_ui(S, S, 2);
    ecc_field_mod(S, S, E->p);

    mpz_mul_ui(M, XX, 3);
    mpz_mul(tmp, ZZ, ZZ);
    ecc_field_mod(tmp, tmp, E->p);
    mpz_mul(tmp, tmp, E->a);
    mpz_add(M, M, tmp);
    ecc_field_mod(M, M, E->p);

    mpz_mul(T, M, M);
    mpz_mul_ui(tmp, S, 2);
    mpz_sub(T, T, tmp);
    ecc_field_mod(T, T, E->p);

    mpz_set(X3, T);

    mpz_sub(Y3, S, T);
    mpz_mul(Y3, Y3, M);
    mpz_mul_ui(tmp, YYYY, 8);
    mpz_sub(Y3, Y3, tmp);
    ecc_field_mod(Y3, Y3, E->p);

    mpz_add(Z3, P->Y, P->Z);
    mpz_mul(Z3, Z3, Z3);
    mpz_sub(Z3, Z3, YY);
    mpz_sub(Z3, Z3, ZZ);
    ecc_field_mod(Z3, Z3, E->p);

    PointObject *R = ecc_point_new_jacobian(E, X3, Y3, Z3, 0);

    mpz_clears(XX, YY, YYYY, ZZ, S, M, T, X3, Y3, Z3, tmp, NULL);
    return R;
}

PointObject *ecc_point_add_raw(PointObject *P, PointObject *Q) {
    if (!points_same_curve(P, Q)) {
        PyErr_SetString(PyExc_ValueError, "points belong to different curves");
        return NULL;
    }

    CurveObject *E = P->curve;

    if (P->infinity) {
        return ecc_point_new_jacobian(E, Q->X, Q->Y, Q->Z, Q->infinity);
    }

    if (Q->infinity) {
        return ecc_point_new_jacobian(E, P->X, P->Y, P->Z, P->infinity);
    }

    mpz_t Z1Z1, Z2Z2, U1, U2, S1, S2, H, I, J, r, V;
    mpz_t X3, Y3, Z3, tmp;
    mpz_inits(
        Z1Z1, Z2Z2, U1, U2, S1, S2, H, I, J, r, V,
        X3, Y3, Z3, tmp, NULL
    );

    mpz_mul(Z1Z1, P->Z, P->Z);
    ecc_field_mod(Z1Z1, Z1Z1, E->p);

    mpz_mul(Z2Z2, Q->Z, Q->Z);
    ecc_field_mod(Z2Z2, Z2Z2, E->p);

    mpz_mul(U1, P->X, Z2Z2);
    ecc_field_mod(U1, U1, E->p);

    mpz_mul(U2, Q->X, Z1Z1);
    ecc_field_mod(U2, U2, E->p);

    mpz_mul(S1, Q->Z, Z2Z2);
    mpz_mul(S1, S1, P->Y);
    ecc_field_mod(S1, S1, E->p);

    mpz_mul(S2, P->Z, Z1Z1);
    mpz_mul(S2, S2, Q->Y);
    ecc_field_mod(S2, S2, E->p);

    if (mpz_cmp(U1, U2) == 0) {
        PointObject *R;
        if (mpz_cmp(S1, S2) == 0) {
            R = ecc_point_double_raw(P);
        } else {
            R = point_infinity(E);
        }
        mpz_clears(
            Z1Z1, Z2Z2, U1, U2, S1, S2, H, I, J, r, V,
            X3, Y3, Z3, tmp, NULL
        );
        return R;
    }

    mpz_sub(H, U2, U1);
    ecc_field_mod(H, H, E->p);

    mpz_mul_ui(I, H, 2);
    mpz_mul(I, I, I);
    ecc_field_mod(I, I, E->p);

    mpz_mul(J, H, I);
    ecc_field_mod(J, J, E->p);

    mpz_sub(r, S2, S1);
    mpz_mul_ui(r, r, 2);
    ecc_field_mod(r, r, E->p);

    mpz_mul(V, U1, I);
    ecc_field_mod(V, V, E->p);

    mpz_mul(X3, r, r);
    mpz_sub(X3, X3, J);
    mpz_mul_ui(tmp, V, 2);
    mpz_sub(X3, X3, tmp);
    ecc_field_mod(X3, X3, E->p);

    mpz_sub(Y3, V, X3);
    mpz_mul(Y3, Y3, r);
    mpz_mul(tmp, S1, J);
    mpz_mul_ui(tmp, tmp, 2);
    mpz_sub(Y3, Y3, tmp);
    ecc_field_mod(Y3, Y3, E->p);

    mpz_add(Z3, P->Z, Q->Z);
    mpz_mul(Z3, Z3, Z3);
    mpz_sub(Z3, Z3, Z1Z1);
    mpz_sub(Z3, Z3, Z2Z2);
    mpz_mul(Z3, Z3, H);
    ecc_field_mod(Z3, Z3, E->p);

    PointObject *R = ecc_point_new_jacobian(E, X3, Y3, Z3, 0);

    mpz_clears(
        Z1Z1, Z2Z2, U1, U2, S1, S2, H, I, J, r, V,
        X3, Y3, Z3, tmp, NULL
    );
    return R;
}

static PyObject *Point_add(PyObject *left, PyObject *right) {
    if (!PyObject_TypeCheck(left, &PointType) ||
        !PyObject_TypeCheck(right, &PointType)) {
        Py_RETURN_NOTIMPLEMENTED;
    }

    return (PyObject *)ecc_point_add_raw((PointObject *)left, (PointObject *)right);
}

static PointObject *point_mul_abs(PointObject *P, const mpz_t n) {
    PointObject *result = point_infinity(P->curve);
    if (!result) {
        return NULL;
    }

    PointObject *addend = ecc_point_new_jacobian(P->curve, P->X, P->Y, P->Z, P->infinity);
    if (!addend) {
        Py_DECREF(result);
        return NULL;
    }

    mpz_t k;
    mpz_init_set(k, n);

    while (mpz_sgn(k) > 0) {
        if (mpz_odd_p(k)) {
            PointObject *next = ecc_point_add_raw(result, addend);
            Py_DECREF(result);
            result = next;
            if (!result) {
                Py_DECREF(addend);
                mpz_clear(k);
                return NULL;
            }
        }

        mpz_fdiv_q_2exp(k, k, 1);

        if (mpz_sgn(k) > 0) {
            PointObject *next_addend = ecc_point_double_raw(addend);
            Py_DECREF(addend);
            addend = next_addend;
            if (!addend) {
                Py_DECREF(result);
                mpz_clear(k);
                return NULL;
            }
        }
    }

    Py_DECREF(addend);
    mpz_clear(k);
    return result;
}

static PointObject *point_negate_raw(PointObject *P) {
    PyObject *neg = Point_negative((PyObject *)P);
    return (PointObject *)neg;
}

PointObject *ecc_point_mul_binary_raw(PointObject *P, const mpz_t n) {
    if (mpz_sgn(n) < 0) {
        mpz_t abs_n;
        mpz_init(abs_n);
        mpz_abs(abs_n, n);

        PointObject *pos = point_mul_abs(P, abs_n);
        mpz_clear(abs_n);
        if (!pos) {
            return NULL;
        }

        PointObject *neg = point_negate_raw(pos);
        Py_DECREF(pos);
        return neg;
    }

    return point_mul_abs(P, n);
}

PointObject *ecc_point_mul_ternary_raw(PointObject *P, const mpz_t n) {
    if (mpz_sgn(n) < 0) {
        mpz_t abs_n;
        mpz_init(abs_n);
        mpz_abs(abs_n, n);

        PointObject *pos = ecc_point_mul_ternary_raw(P, abs_n);
        mpz_clear(abs_n);
        if (!pos) {
            return NULL;
        }

        PointObject *neg = point_negate_raw(pos);
        Py_DECREF(pos);
        return neg;
    }

    PointObject *result = point_infinity(P->curve);
    PointObject *power = ecc_point_new_jacobian(P->curve, P->X, P->Y, P->Z, P->infinity);
    if (!result || !power) {
        Py_XDECREF(result);
        Py_XDECREF(power);
        return NULL;
    }

    mpz_t k;
    mpz_init_set(k, n);

    while (mpz_sgn(k) > 0) {
        unsigned long digit = mpz_tdiv_q_ui(k, k, 3);

        if (digit == 1) {
            PointObject *next = ecc_point_add_raw(result, power);
            Py_DECREF(result);
            result = next;
            if (!result) {
                Py_DECREF(power);
                mpz_clear(k);
                return NULL;
            }
        } else if (digit == 2) {
            PointObject *two_power = ecc_point_double_raw(power);
            if (!two_power) {
                Py_DECREF(result);
                Py_DECREF(power);
                mpz_clear(k);
                return NULL;
            }

            PointObject *next = ecc_point_add_raw(result, two_power);
            Py_DECREF(two_power);
            Py_DECREF(result);
            result = next;
            if (!result) {
                Py_DECREF(power);
                mpz_clear(k);
                return NULL;
            }
        }

        if (mpz_sgn(k) > 0) {
            PointObject *two_power = ecc_point_double_raw(power);
            if (!two_power) {
                Py_DECREF(result);
                Py_DECREF(power);
                mpz_clear(k);
                return NULL;
            }

            PointObject *three_power = ecc_point_add_raw(two_power, power);
            Py_DECREF(two_power);
            Py_DECREF(power);
            power = three_power;
            if (!power) {
                Py_DECREF(result);
                mpz_clear(k);
                return NULL;
            }
        }
    }

    Py_DECREF(power);
    mpz_clear(k);
    return result;
}

static int py_scalar_to_mpz(PyObject *obj, mpz_t out) {
    if (!PyLong_Check(obj)) {
        PyErr_SetString(PyExc_TypeError, "scalar must be an integer");
        return -1;
    }
    return ecc_py_to_mpz(obj, out);
}

static PyObject *Point_multiply(PyObject *left, PyObject *right) {
    PointObject *P;
    PyObject *scalar;

    if (PyObject_TypeCheck(left, &PointType)) {
        P = (PointObject *)left;
        scalar = right;
    } else if (PyObject_TypeCheck(right, &PointType)) {
        P = (PointObject *)right;
        scalar = left;
    } else {
        Py_RETURN_NOTIMPLEMENTED;
    }

    mpz_t n;
    mpz_init(n);

    if (py_scalar_to_mpz(scalar, n) < 0) {
        mpz_clear(n);
        return NULL;
    }

    PointObject *res = ecc_point_mul_binary_raw(P, n);
    mpz_clear(n);
    return (PyObject *)res;
}

static PyObject *Point_power(PyObject *base, PyObject *exp, PyObject *mod) {
    if (mod && mod != Py_None) {
        PyErr_SetString(PyExc_TypeError, "modular point exponentiation is not supported");
        return NULL;
    }

    if (!PyObject_TypeCheck(base, &PointType)) {
        Py_RETURN_NOTIMPLEMENTED;
    }

    mpz_t n;
    mpz_init(n);

    if (py_scalar_to_mpz(exp, n) < 0) {
        mpz_clear(n);
        return NULL;
    }

    PointObject *res = ecc_point_mul_binary_raw((PointObject *)base, n);
    mpz_clear(n);
    return (PyObject *)res;
}

static PyObject *Point_mul_binary(PointObject *self, PyObject *args) {
    PyObject *n_obj;
    if (!PyArg_ParseTuple(args, "O", &n_obj)) {
        return NULL;
    }

    mpz_t n;
    mpz_init(n);

    if (py_scalar_to_mpz(n_obj, n) < 0) {
        mpz_clear(n);
        return NULL;
    }

    PointObject *res = ecc_point_mul_binary_raw(self, n);
    mpz_clear(n);
    return (PyObject *)res;
}

static PyObject *Point_mul_ternary(PointObject *self, PyObject *args) {
    PyObject *n_obj;
    if (!PyArg_ParseTuple(args, "O", &n_obj)) {
        return NULL;
    }

    mpz_t n;
    mpz_init(n);

    if (py_scalar_to_mpz(n_obj, n) < 0) {
        mpz_clear(n);
        return NULL;
    }

    PointObject *res = ecc_point_mul_ternary_raw(self, n);
    mpz_clear(n);
    return (PyObject *)res;
}

static PyMethodDef Point_methods[] = {
    {
        "mul_binary",
        (PyCFunction)Point_mul_binary,
        METH_VARARGS,
        "Multiply this point by an integer using binary double-and-add."
    },
    {
        "mul_ternary",
        (PyCFunction)Point_mul_ternary,
        METH_VARARGS,
        "Multiply this point by an integer using ternary decomposition."
    },
    {NULL}
};

static PyNumberMethods Point_as_number = {
    .nb_negative = Point_negative,
    .nb_add = Point_add,
    .nb_multiply = Point_multiply,
    .nb_power = Point_power,
};
