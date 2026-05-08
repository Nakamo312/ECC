#include "ecc_point.h"
#include "ecc_convert.h"
#include "ecc_field.h"

static void Point_dealloc(PointObject *self);

static PyObject *Point_get_x(PointObject *self, void *closure);
static PyObject *Point_get_y(PointObject *self, void *closure);
static PyObject *Point_get_curve(PointObject *self, void *closure);

static PyObject *Point_repr(PointObject *self);

static PyObject *Point_negative(PyObject *self);
static PyObject *Point_add(PyObject *left, PyObject *right);

static PyNumberMethods Point_as_number;

static PyGetSetDef Point_getset[];

PyTypeObject PointType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "ecc.Point",
    .tp_basicsize = sizeof(PointObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_doc = "Point on elliptic curve over Fp",
    .tp_dealloc = (destructor)Point_dealloc,
    .tp_repr = (reprfunc)Point_repr,
    .tp_as_number = &Point_as_number,
    .tp_getset = Point_getset,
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

PointObject *ecc_point_new(CurveObject *curve, const mpz_t x, const mpz_t y, int infinity) {
    PointObject *point = PyObject_New(PointObject, &PointType);
    if (!point) {
        return NULL;
    }

    Py_INCREF(curve);
    point->curve = curve;

    mpz_init(point->x);
    mpz_init(point->y);

    if (infinity) {
        mpz_set_ui(point->x, 0);
        mpz_set_ui(point->y, 0);
        point->infinity = 1;
    } else {
        mpz_set(point->x, x);
        mpz_set(point->y, y);
        point->infinity = 0;
    }

    return point;
}

static void Point_dealloc(PointObject *self) {
    Py_XDECREF(self->curve);
    mpz_clears(self->x, self->y, NULL);
    Py_TYPE(self)->tp_free((PyObject *)self);
}

static PyObject *Point_get_x(PointObject *self, void *closure) {
    (void)closure;

    if (self->infinity) {
        Py_RETURN_NONE;
    }

    return ecc_mpz_to_py(self->x);
}

static PyObject *Point_get_y(PointObject *self, void *closure) {
    (void)closure;

    if (self->infinity) {
        Py_RETURN_NONE;
    }

    return ecc_mpz_to_py(self->y);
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

    PyObject *x = ecc_mpz_to_py(self->x);
    PyObject *y = ecc_mpz_to_py(self->y);

    if (!x || !y) {
        Py_XDECREF(x);
        Py_XDECREF(y);
        return NULL;
    }

    PyObject *res = PyUnicode_FromFormat(
        "Point(x=%R, y=%R)", x, y
    );

    Py_DECREF(x);
    Py_DECREF(y);

    return res;
}

static PyObject *Point_negative(PyObject *self) {
    PointObject *P = (PointObject *)self;

    if (P->infinity) {
        return (PyObject *)ecc_point_new(P->curve, P->x, P->y, 1);
    }

    mpz_t ny;
    mpz_init(ny);

    mpz_neg(ny, P->y);
    ecc_field_mod(ny, ny, P->curve->p);

    PointObject *res = ecc_point_new(P->curve, P->x, ny, 0);

    mpz_clear(ny);

    return (PyObject *)res;
}

static int points_same_curve(PointObject *P, PointObject *Q) {
    return P->curve == Q->curve;
}

static PyObject *Point_add(PyObject *left, PyObject *right) {
    if (!PyObject_TypeCheck(left, &PointType) ||
        !PyObject_TypeCheck(right, &PointType)) {
        Py_RETURN_NOTIMPLEMENTED;
    }

    PointObject *P = (PointObject *)left;
    PointObject *Q = (PointObject *)right;

    if (!points_same_curve(P, Q)) {
        PyErr_SetString(PyExc_ValueError, "points belong to different curves");
        return NULL;
    }

    CurveObject *E = P->curve;

    if (P->infinity) {
        return (PyObject *)ecc_point_new(E, Q->x, Q->y, Q->infinity);
    }

    if (Q->infinity) {
        return (PyObject *)ecc_point_new(E, P->x, P->y, P->infinity);
    }

    mpz_t lambda, numerator, denominator, inv;
    mpz_t x3, y3, tmp, ysum;

    mpz_inits(lambda, numerator, denominator, inv, x3, y3, tmp, ysum, NULL);

    if (mpz_cmp(P->x, Q->x) == 0) {
        mpz_add(ysum, P->y, Q->y);
        ecc_field_mod(ysum, ysum, E->p);

        if (mpz_sgn(ysum) == 0) {
            mpz_clears(lambda, numerator, denominator, inv, x3, y3, tmp, ysum, NULL);
            return (PyObject *)ecc_point_new(E, P->x, P->y, 1);
        }
    }

    if (mpz_cmp(P->x, Q->x) == 0 && mpz_cmp(P->y, Q->y) == 0) {
        if (mpz_sgn(P->y) == 0) {
            mpz_clears(lambda, numerator, denominator, inv, x3, y3, tmp, ysum, NULL);
            return (PyObject *)ecc_point_new(E, P->x, P->y, 1);
        }

        /* lambda = (3*x1^2 + a) / (2*y1) */
        mpz_mul(numerator, P->x, P->x);
        mpz_mul_ui(numerator, numerator, 3);
        mpz_add(numerator, numerator, E->a);
        ecc_field_mod(numerator, numerator, E->p);

        mpz_mul_ui(denominator, P->y, 2);
        ecc_field_mod(denominator, denominator, E->p);
    } else {
        /* lambda = (y2 - y1) / (x2 - x1) */
        mpz_sub(numerator, Q->y, P->y);
        ecc_field_mod(numerator, numerator, E->p);

        mpz_sub(denominator, Q->x, P->x);
        ecc_field_mod(denominator, denominator, E->p);
    }

    if (!ecc_field_inv(inv, denominator, E->p)) {
        mpz_clears(lambda, numerator, denominator, inv, x3, y3, tmp, ysum, NULL);
        PyErr_SetString(PyExc_ZeroDivisionError, "division by zero in point addition");
        return NULL;
    }

    /* lambda = numerator * inv mod p */
    mpz_mul(lambda, numerator, inv);
    ecc_field_mod(lambda, lambda, E->p);

    /* x3 = lambda^2 - x1 - x2 */
    mpz_mul(x3, lambda, lambda);
    mpz_sub(x3, x3, P->x);
    mpz_sub(x3, x3, Q->x);
    ecc_field_mod(x3, x3, E->p);

    /* y3 = lambda * (x1 - x3) - y1 */
    mpz_sub(tmp, P->x, x3);
    mpz_mul(y3, lambda, tmp);
    mpz_sub(y3, y3, P->y);
    ecc_field_mod(y3, y3, E->p);

    PointObject *R = ecc_point_new(E, x3, y3, 0);

    mpz_clears(lambda, numerator, denominator, inv, x3, y3, tmp, ysum, NULL);

    return (PyObject *)R;
}

static PyNumberMethods Point_as_number = {
    .nb_negative = Point_negative,
    .nb_add = Point_add,
};
