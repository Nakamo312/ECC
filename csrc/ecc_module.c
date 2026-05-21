/* ecc_module.c */

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include "ecc_convert.h"
#include "ecc_curve.h"
#include "ecc_point.h"

static PyObject *ecc_ternary_digits(PyObject *self, PyObject *args) {
    (void)self;

    PyObject *n_obj;
    if (!PyArg_ParseTuple(args, "O", &n_obj)) {
        return NULL;
    }

    mpz_t n;
    mpz_init(n);

    if (ecc_py_to_mpz(n_obj, n) < 0) {
        mpz_clear(n);
        return NULL;
    }

    if (mpz_sgn(n) < 0) {
        mpz_clear(n);
        PyErr_SetString(PyExc_ValueError, "n must be non-negative");
        return NULL;
    }

    PyObject *digits = PyList_New(0);
    if (!digits) {
        mpz_clear(n);
        return NULL;
    }

    if (mpz_sgn(n) == 0) {
        PyObject *zero = PyLong_FromLong(0);
        if (!zero || PyList_Append(digits, zero) < 0) {
            Py_XDECREF(zero);
            Py_DECREF(digits);
            mpz_clear(n);
            return NULL;
        }
        Py_DECREF(zero);
        mpz_clear(n);
        return digits;
    }

    while (mpz_sgn(n) > 0) {
        unsigned long digit = mpz_tdiv_q_ui(n, n, 3);
        PyObject *digit_obj = PyLong_FromUnsignedLong(digit);
        if (!digit_obj || PyList_Append(digits, digit_obj) < 0) {
            Py_XDECREF(digit_obj);
            Py_DECREF(digits);
            mpz_clear(n);
            return NULL;
        }
        Py_DECREF(digit_obj);
    }

    mpz_clear(n);
    return digits;
}

static PyMethodDef ecc_methods[] = {
    {
        "ternary_digits",
        ecc_ternary_digits,
        METH_VARARGS,
        "Return the least-significant-first ternary digits of a non-negative integer."
    },
    {NULL}
};

static PyModuleDef ecc_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "ecc._core",
    .m_doc = "Elliptic curve arithmetic over prime fields",
    .m_size = -1,
    .m_methods = ecc_methods,
};

PyMODINIT_FUNC PyInit__core(void) {
    PyObject *module = PyModule_Create(&ecc_module);
    if (!module) {
        return NULL;
    }

    if (ecc_curve_register(module) < 0) {
        Py_DECREF(module);
        return NULL;
    }

    if (ecc_point_register(module) < 0) {
        Py_DECREF(module);
        return NULL;
    }

    return module;
}
