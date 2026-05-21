#include "ecc_curve.h"
#include "ecc_convert.h"
#include "ecc_field.h"
#include "ecc_point.h"

static int Curve_init(CurveObject *self, PyObject *args, PyObject *kwds);
static void Curve_dealloc(CurveObject *self);
static PyObject *Curve_repr(CurveObject *self);

static PyObject *Curve_get_p(CurveObject *self, void *closure);
static PyObject *Curve_get_a(CurveObject *self, void *closure);
static PyObject *Curve_get_b(CurveObject *self, void *closure);

static PyGetSetDef Curve_getset[];

static PyObject *Curve_is_on_curve(CurveObject *self, PyObject *args);
static PyMethodDef Curve_methods[];

static PyObject *Curve_point(CurveObject *self, PyObject *args);
static PyObject *Curve_infinity(CurveObject *self, PyObject *Py_UNUSED(ignored));
static PyObject *Curve_find_point(CurveObject *self, PyObject *args, PyObject *kwds);
static PyObject *Curve_order(CurveObject *self, PyObject *Py_UNUSED(ignored));

static void curve_clear_mpz(CurveObject *self);

PyTypeObject CurveType = {
    PyVarObject_HEAD_INIT(NULL, 0)

    .tp_name = "ecc.Curve",
    .tp_basicsize = sizeof(CurveObject),
    .tp_itemsize = 0,

    .tp_dealloc = (destructor)Curve_dealloc,
    .tp_repr = (reprfunc)Curve_repr,

    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_doc = "Elliptic curve over Fp",

    .tp_getset = Curve_getset,
    .tp_init = (initproc)Curve_init,
    .tp_new = PyType_GenericNew,
    .tp_methods = Curve_methods,
};

int ecc_curve_register(PyObject *module) {
    if (PyType_Ready(&CurveType) < 0) {
        return -1;
    }

    Py_INCREF(&CurveType);

    if (PyModule_AddObject(module, "Curve", (PyObject *)&CurveType) < 0) {
        Py_DECREF(&CurveType);
        return -1;
    }

    return 0;
}

static int ecc_curve_is_nonsingular(CurveObject *self) {
    mpz_t t1, t2, disc;

    mpz_inits(t1, t2, disc, NULL);

    /* t1 = 4a^3 */
    mpz_pow_ui(t1, self->a, 3);
    mpz_mul_ui(t1, t1, 4);

    /* t2 = 27b^2 */
    mpz_pow_ui(t2, self->b, 2);
    mpz_mul_ui(t2, t2, 27);

    /* disc = 4a^3 + 27b^2 mod p */
    mpz_add(disc, t1, t2);
    ecc_field_mod(disc, disc, self->p);

    int ok = mpz_sgn(disc) != 0;

    mpz_clears(t1, t2, disc, NULL);

    return ok;
}

static int Curve_init(CurveObject *self, PyObject *args, PyObject *kwds) {
    PyObject *p_obj;
    PyObject *a_obj;
    PyObject *b_obj;

    static char *kwlist[] = {"p", "a", "b", NULL};

    if (!PyArg_ParseTupleAndKeywords(
            args, kwds, "OOO", kwlist,
            &p_obj, &a_obj, &b_obj
        )) {
        return -1;
    }

    curve_clear_mpz(self);
    mpz_inits(self->p, self->a, self->b, NULL);
    self->initialized = 1;

    if (ecc_py_to_mpz(p_obj, self->p) < 0 ||
        ecc_py_to_mpz(a_obj, self->a) < 0 ||
        ecc_py_to_mpz(b_obj, self->b) < 0) {
        curve_clear_mpz(self);
        return -1;
    }

    if (mpz_cmp_ui(self->p, 3) <= 0) {
        curve_clear_mpz(self);
        PyErr_SetString(PyExc_ValueError, "p must be greater than 3");
        return -1;
    }

    if (!ecc_field_is_probable_prime(self->p)) {
        curve_clear_mpz(self);
        PyErr_SetString(PyExc_ValueError, "p must be prime");
        return -1;
    }

    ecc_field_mod(self->a, self->a, self->p);
    ecc_field_mod(self->b, self->b, self->p);

    if (!ecc_curve_is_nonsingular(self)) {
        curve_clear_mpz(self);
        PyErr_SetString(
            PyExc_ValueError,
            "singular curve: 4*a^3 + 27*b^2 == 0 mod p"
        );
        return -1;
    }

    return 0;
}

static void curve_clear_mpz(CurveObject *self) {
    if (self->initialized) {
        mpz_clears(self->p, self->a, self->b, NULL);
        self->initialized = 0;
    }
}

static void Curve_dealloc(CurveObject *self) {
    curve_clear_mpz(self);
    Py_TYPE(self)->tp_free((PyObject *)self);
}

static PyObject *Curve_get_p(CurveObject *self, void *closure) {
    (void)closure;
    return ecc_mpz_to_py(self->p);
}

static PyObject *Curve_get_a(CurveObject *self, void *closure) {
    (void)closure;
    return ecc_mpz_to_py(self->a);
}

static PyObject *Curve_get_b(CurveObject *self, void *closure) {
    (void)closure;
    return ecc_mpz_to_py(self->b);
}

static PyGetSetDef Curve_getset[] = {
    {"p", (getter)Curve_get_p, NULL, "field modulus", NULL},
    {"a", (getter)Curve_get_a, NULL, "coefficient a", NULL},
    {"b", (getter)Curve_get_b, NULL, "coefficient b", NULL},
    {NULL}
};


static PyObject *Curve_repr(CurveObject *self) {
    PyObject *p = ecc_mpz_to_py(self->p);
    PyObject *a = ecc_mpz_to_py(self->a);
    PyObject *b = ecc_mpz_to_py(self->b);

    if (!p || !a || !b) {
        Py_XDECREF(p);
        Py_XDECREF(a);
        Py_XDECREF(b);
        return NULL;
    }

    PyObject *res = PyUnicode_FromFormat(
        "Curve(p=%R, a=%R, b=%R)", p, a, b
    );

    Py_DECREF(p);
    Py_DECREF(a);
    Py_DECREF(b);

    return res;
}

static int ecc_curve_contains_raw(CurveObject *self, const mpz_t x, const mpz_t y) {
    mpz_t lhs, rhs, tmp;

    mpz_inits(lhs, rhs, tmp, NULL);

    /* lhs = y^2 mod p */
    mpz_mul(lhs, y, y);
    ecc_field_mod(lhs, lhs, self->p);

    /* rhs = x^3 + a*x + b mod p */
    mpz_pow_ui(rhs, x, 3);

    mpz_mul(tmp, self->a, x);
    mpz_add(rhs, rhs, tmp);
    mpz_add(rhs, rhs, self->b);

    ecc_field_mod(rhs, rhs, self->p);

    int ok = mpz_cmp(lhs, rhs) == 0;

    mpz_clears(lhs, rhs, tmp, NULL);

    return ok;
}

static PyObject *Curve_is_on_curve(CurveObject *self, PyObject *args) {
    PyObject *x_obj;
    PyObject *y_obj;

    if (!PyArg_ParseTuple(args, "OO", &x_obj, &y_obj)) {
        return NULL;
    }

    mpz_t x, y;
    mpz_inits(x, y, NULL);

    if (ecc_py_to_mpz(x_obj, x) < 0 ||
        ecc_py_to_mpz(y_obj, y) < 0) {
        mpz_clears(x, y, NULL);
        return NULL;
    }

    ecc_field_mod(x, x, self->p);
    ecc_field_mod(y, y, self->p);

    int ok = ecc_curve_contains_raw(self, x, y);

    mpz_clears(x, y, NULL);

    if (ok) {
        Py_RETURN_TRUE;
    }

    Py_RETURN_FALSE;
}

static PyObject *Curve_point(CurveObject *self, PyObject *args) {
    PyObject *x_obj;
    PyObject *y_obj;

    if (!PyArg_ParseTuple(args, "OO", &x_obj, &y_obj)) {
        return NULL;
    }

    mpz_t x, y;
    mpz_inits(x, y, NULL);

    if (ecc_py_to_mpz(x_obj, x) < 0 ||
        ecc_py_to_mpz(y_obj, y) < 0) {
        mpz_clears(x, y, NULL);
        return NULL;
    }

    ecc_field_mod(x, x, self->p);
    ecc_field_mod(y, y, self->p);

    if (!ecc_curve_contains_raw(self, x, y)) {
        mpz_clears(x, y, NULL);
        PyErr_SetString(PyExc_ValueError, "point is not on curve");
        return NULL;
    }

    PointObject *point = ecc_point_new(self, x, y, 0);

    mpz_clears(x, y, NULL);

    return (PyObject *)point;
}

static PyObject *Curve_infinity(CurveObject *self, PyObject *Py_UNUSED(ignored)) {
    return (PyObject *)ecc_point_new(self, self->p, self->p, 1);
}

static void ecc_curve_rhs(CurveObject *self, mpz_t rhs, const mpz_t x) {
    mpz_t tmp;
    mpz_init(tmp);

    mpz_powm_ui(rhs, x, 3, self->p);
    mpz_mul(tmp, self->a, x);
    mpz_add(rhs, rhs, tmp);
    mpz_add(rhs, rhs, self->b);
    ecc_field_mod(rhs, rhs, self->p);

    mpz_clear(tmp);
}

static PyObject *Curve_find_point(CurveObject *self, PyObject *args, PyObject *kwds) {
    PyObject *start_obj = NULL;
    static char *kwlist[] = {"start", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kwds, "|O", kwlist, &start_obj)) {
        return NULL;
    }

    mpz_t x, attempts, rhs, y;
    mpz_inits(x, attempts, rhs, y, NULL);

    if (start_obj) {
        if (ecc_py_to_mpz(start_obj, x) < 0) {
            mpz_clears(x, attempts, rhs, y, NULL);
            return NULL;
        }
        ecc_field_mod(x, x, self->p);
    } else {
        mpz_set_ui(x, 0);
    }

    mpz_set_ui(attempts, 0);

    while (mpz_cmp(attempts, self->p) < 0) {
        ecc_curve_rhs(self, rhs, x);

        if (ecc_field_sqrt(y, rhs, self->p)) {
            PointObject *point = ecc_point_new(self, x, y, 0);
            mpz_clears(x, attempts, rhs, y, NULL);
            return (PyObject *)point;
        }

        mpz_add_ui(x, x, 1);
        if (mpz_cmp(x, self->p) >= 0) {
            mpz_sub(x, x, self->p);
        }
        mpz_add_ui(attempts, attempts, 1);
    }

    mpz_clears(x, attempts, rhs, y, NULL);
    PyErr_SetString(PyExc_RuntimeError, "failed to find a point on the curve");
    return NULL;
}

static int point_key(PointObject *P, PyObject **key) {
    if (P->infinity) {
        *key = PyUnicode_FromString("O");
        return *key ? 0 : -1;
    }

    mpz_t x, y;
    mpz_inits(x, y, NULL);

    int ok = ecc_point_to_affine(P, x, y);
    if (ok < 0) {
        mpz_clears(x, y, NULL);
        return -1;
    }

    PyObject *x_obj = ecc_mpz_to_py(x);
    PyObject *y_obj = ecc_mpz_to_py(y);
    mpz_clears(x, y, NULL);

    if (!x_obj || !y_obj) {
        Py_XDECREF(x_obj);
        Py_XDECREF(y_obj);
        return -1;
    }

    *key = PyTuple_Pack(2, x_obj, y_obj);
    Py_DECREF(x_obj);
    Py_DECREF(y_obj);

    return *key ? 0 : -1;
}

static int point_is_infinity(PointObject *P) {
    return P->infinity || mpz_sgn(P->Z) == 0;
}

static PyObject *curve_order_naive(CurveObject *self, PyObject *Py_UNUSED(ignored)) {
    mpz_t x, rhs, order;
    mpz_inits(x, rhs, order, NULL);

    mpz_set_ui(order, 1);

    for (mpz_set_ui(x, 0); mpz_cmp(x, self->p) < 0; mpz_add_ui(x, x, 1)) {
        ecc_curve_rhs(self, rhs, x);
        int symbol = ecc_field_legendre(rhs, self->p);

        if (symbol == 0) {
            mpz_add_ui(order, order, 1);
        } else if (symbol == 1) {
            mpz_add_ui(order, order, 2);
        }
    }

    PyObject *res = ecc_mpz_to_py(order);
    mpz_clears(x, rhs, order, NULL);
    return res;
}

static PointObject *curve_find_point_raw(CurveObject *self, unsigned long start) {
    mpz_t x, attempts, rhs, y;
    mpz_inits(x, attempts, rhs, y, NULL);

    mpz_set_ui(x, start);
    ecc_field_mod(x, x, self->p);
    mpz_set_ui(attempts, 0);

    while (mpz_cmp(attempts, self->p) < 0) {
        ecc_curve_rhs(self, rhs, x);

        if (ecc_field_sqrt(y, rhs, self->p)) {
            PointObject *point = ecc_point_new(self, x, y, 0);
            mpz_clears(x, attempts, rhs, y, NULL);
            return point;
        }

        mpz_add_ui(x, x, 1);
        if (mpz_cmp(x, self->p) >= 0) {
            mpz_sub(x, x, self->p);
        }
        mpz_add_ui(attempts, attempts, 1);
    }

    mpz_clears(x, attempts, rhs, y, NULL);
    PyErr_SetString(PyExc_RuntimeError, "failed to find a point on the curve");
    return NULL;
}

static int shanks_mestre_candidate(CurveObject *self, PointObject *P, mpz_t out_order) {
    mpz_t four_p, h, interval, m_mpz, scalar, t, order;
    mpz_t im, j_mpz;
    mpz_inits(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);

    mpz_mul_ui(four_p, self->p, 4);
    ecc_int_sqrt_floor(h, four_p);
    mpz_mul_ui(interval, h, 2);
    mpz_add_ui(interval, interval, 1);
    ecc_int_sqrt_ceil(m_mpz, interval);

    if (!mpz_fits_ulong_p(m_mpz)) {
        mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
        PyErr_SetString(PyExc_OverflowError, "Shanks-Mestre table is too large for this build");
        return -1;
    }

    unsigned long m = mpz_get_ui(m_mpz);
    PyObject *babies = PyDict_New();
    if (!babies) {
        mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
        return -1;
    }

    PointObject *baby = ecc_point_new(self, self->p, self->p, 1);
    PointObject *step = NULL;
    if (!baby) {
        Py_DECREF(babies);
        mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
        return -1;
    }

    for (unsigned long j = 0; j < m; j++) {
        PyObject *key = NULL;
        if (point_key(baby, &key) < 0) {
            Py_DECREF(babies);
            Py_DECREF(baby);
            mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
            return -1;
        }

        int contains = PyDict_Contains(babies, key);
        if (contains < 0) {
            Py_DECREF(key);
            Py_DECREF(babies);
            Py_DECREF(baby);
            mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
            return -1;
        }

        PyObject *value = NULL;
        if (!contains) {
            value = PyLong_FromUnsignedLong(j);
        }
        if ((!contains && !value) || (!contains && PyDict_SetItem(babies, key, value) < 0)) {
            Py_XDECREF(value);
            Py_DECREF(key);
            Py_DECREF(babies);
            Py_DECREF(baby);
            mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
            return -1;
        }
        Py_XDECREF(value);
        Py_DECREF(key);

        if (j + 1 < m) {
            PointObject *next = ecc_point_add_raw(baby, P);
            Py_DECREF(baby);
            baby = next;
            if (!baby) {
                Py_DECREF(babies);
                mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
                return -1;
            }
        }
    }

    mpz_add_ui(scalar, self->p, 1);
    mpz_add(scalar, scalar, h);
    PointObject *Q = ecc_point_mul_binary_raw(P, scalar);
    if (!Q) {
        Py_DECREF(babies);
        Py_DECREF(baby);
        mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
        return -1;
    }

    step = ecc_point_mul_binary_raw(P, m_mpz);
    if (!step) {
        Py_DECREF(Q);
        Py_DECREF(babies);
        Py_DECREF(baby);
        mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
        return -1;
    }

    PyObject *neg_step_obj = PyNumber_Negative((PyObject *)step);
    if (!neg_step_obj) {
        Py_DECREF(step);
        Py_DECREF(Q);
        Py_DECREF(babies);
        Py_DECREF(baby);
        mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
        return -1;
    }
    PointObject *neg_step = (PointObject *)neg_step_obj;

    PointObject *giant = Q;
    int found = 0;

    for (unsigned long i = 0; i <= m; i++) {
        PyObject *key = NULL;
        if (point_key(giant, &key) < 0) {
            Py_DECREF(neg_step);
            Py_DECREF(step);
            Py_DECREF(giant);
            Py_DECREF(babies);
            Py_DECREF(baby);
            mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
            return -1;
        }

        PyObject *value = PyDict_GetItemWithError(babies, key);
        Py_DECREF(key);

        if (value) {
            unsigned long j = PyLong_AsUnsignedLong(value);
            if (PyErr_Occurred()) {
                Py_DECREF(neg_step);
                Py_DECREF(step);
                Py_DECREF(giant);
                Py_DECREF(babies);
                Py_DECREF(baby);
                mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
                return -1;
            }

            mpz_mul_ui(im, m_mpz, i);
            mpz_set_ui(j_mpz, j);
            mpz_add(t, im, j_mpz);
            mpz_sub(t, t, h);

            mpz_add_ui(order, self->p, 1);
            mpz_sub(order, order, t);
            mpz_set(out_order, order);
            found = 1;
            break;
        } else if (PyErr_Occurred()) {
            Py_DECREF(neg_step);
            Py_DECREF(step);
            Py_DECREF(giant);
            Py_DECREF(babies);
            Py_DECREF(baby);
            mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
            return -1;
        }

        if (i < m) {
            PointObject *next = ecc_point_add_raw(giant, neg_step);
            Py_DECREF(giant);
            giant = next;
            if (!giant) {
                Py_DECREF(neg_step);
                Py_DECREF(step);
                Py_DECREF(babies);
                Py_DECREF(baby);
                mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);
                return -1;
            }
        }
    }

    Py_DECREF(neg_step);
    Py_DECREF(step);
    Py_DECREF(giant);
    Py_DECREF(babies);
    Py_DECREF(baby);
    mpz_clears(four_p, h, interval, m_mpz, scalar, t, order, im, j_mpz, NULL);

    return found ? 1 : 0;
}

static int point_has_order_at_most(PointObject *P, unsigned long bound) {
    PointObject *acc = ecc_point_new(P->curve, P->curve->p, P->curve->p, 1);
    if (!acc) {
        return -1;
    }

    for (unsigned long k = 1; k <= bound; k++) {
        PointObject *next = ecc_point_add_raw(acc, P);
        Py_DECREF(acc);
        acc = next;

        if (!acc) {
            return -1;
        }

        if (point_is_infinity(acc)) {
            Py_DECREF(acc);
            return 1;
        }
    }

    Py_DECREF(acc);
    return 0;
}

static PyObject *Curve_order(CurveObject *self, PyObject *Py_UNUSED(ignored)) {
    mpz_t candidate, sixteen_p, small_order_bound;
    mpz_inits(candidate, sixteen_p, small_order_bound, NULL);

    mpz_mul_ui(sixteen_p, self->p, 16);
    ecc_int_sqrt_floor(small_order_bound, sixteen_p);

    if (!mpz_fits_ulong_p(small_order_bound)) {
        mpz_clears(candidate, sixteen_p, small_order_bound, NULL);
        PyErr_SetString(PyExc_OverflowError, "Shanks-Mestre small-order bound is too large for this build");
        return NULL;
    }

    unsigned long bound = mpz_get_ui(small_order_bound);

    unsigned long start = 0;
    unsigned long attempts = 0;

    while (attempts < 256) {
        PointObject *P = curve_find_point_raw(self, start);
        if (!P) {
            mpz_clears(candidate, sixteen_p, small_order_bound, NULL);
            return NULL;
        }

        mpz_t px, py;
        mpz_inits(px, py, NULL);
        if (ecc_point_to_affine(P, px, py) < 0) {
            Py_DECREF(P);
            mpz_clears(px, py, candidate, sixteen_p, small_order_bound, NULL);
            return NULL;
        }

        if (mpz_fits_ulong_p(px)) {
            start = mpz_get_ui(px) + 1;
        } else {
            start++;
        }
        mpz_clears(px, py, NULL);
        attempts++;

        int small_order = point_has_order_at_most(P, bound);
        if (small_order < 0) {
            Py_DECREF(P);
            mpz_clears(candidate, sixteen_p, small_order_bound, NULL);
            return NULL;
        }
        if (small_order) {
            Py_DECREF(P);
            continue;
        }

        int rc = shanks_mestre_candidate(self, P, candidate);
        Py_DECREF(P);

        if (rc < 0) {
            mpz_clears(candidate, sixteen_p, small_order_bound, NULL);
            return NULL;
        }

        if (rc == 1) {
            PyObject *res = ecc_mpz_to_py(candidate);
            mpz_clears(candidate, sixteen_p, small_order_bound, NULL);
            return res;
        }
    }

    mpz_clears(candidate, sixteen_p, small_order_bound, NULL);
    PyErr_SetString(PyExc_RuntimeError, "Shanks-Mestre did not find a unique order candidate");
    return NULL;
}

static PyMethodDef Curve_methods[] = {
    {
        "is_on_curve",
        (PyCFunction)Curve_is_on_curve,
        METH_VARARGS,
        "Check whether coordinates satisfy y^2 = x^3 + ax + b over Fp."
    },
    {
        "point",
        (PyCFunction)Curve_point,
        METH_VARARGS,
        "Create a point on this curve."
    },
    {
        "infinity",
        (PyCFunction)Curve_infinity,
        METH_NOARGS,
        "Return the point at infinity."
    },
    {
        "find_point",
        (PyCFunction)Curve_find_point,
        METH_VARARGS | METH_KEYWORDS,
        "Find a point on this curve using Tonelli-Shanks modular square roots."
    },
    {
        "order",
        (PyCFunction)Curve_order,
        METH_NOARGS,
        "Count points on this curve using the Shanks-Mestre baby-step giant-step method."
    },
    {
        "_order_naive",
        (PyCFunction)curve_order_naive,
        METH_NOARGS,
        "Count points by direct enumeration; intended for tests on small fields."
    },
    {NULL}
};
