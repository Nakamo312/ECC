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

    mpz_inits(self->p, self->a, self->b, NULL);

    if (ecc_py_to_mpz(p_obj, self->p) < 0 ||
        ecc_py_to_mpz(a_obj, self->a) < 0 ||
        ecc_py_to_mpz(b_obj, self->b) < 0) {
        return -1;
    }

    if (mpz_cmp_ui(self->p, 3) <= 0) {
        PyErr_SetString(PyExc_ValueError, "p must be greater than 3");
        return -1;
    }

    ecc_field_mod(self->a, self->a, self->p);
    ecc_field_mod(self->b, self->b, self->p);

    if (!ecc_curve_is_nonsingular(self)) {
        PyErr_SetString(
            PyExc_ValueError,
            "singular curve: 4*a^3 + 27*b^2 == 0 mod p"
        );
        return -1;
    }

    return 0;
}

static void Curve_dealloc(CurveObject *self) {
    mpz_clears(self->p, self->a, self->b, NULL);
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
    {NULL}
};
