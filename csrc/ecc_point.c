#include "ecc_point.h"
#include "ecc_convert.h"

static void Point_dealloc(PointObject *self);

static PyObject *Point_get_x(PointObject *self, void *closure);
static PyObject *Point_get_y(PointObject *self, void *closure);
static PyObject *Point_get_curve(PointObject *self, void *closure);

static PyObject *Point_repr(PointObject *self);

static PyGetSetDef Point_getset[];

PyTypeObject PointType = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "ecc.Point",
    .tp_basicsize = sizeof(PointObject),
    .tp_flags = Py_TPFLAGS_DEFAULT,
    .tp_doc = "Point on elliptic curve over Fp",
    .tp_dealloc = (destructor)Point_dealloc,
    .tp_repr = (reprfunc)Point_repr,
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
