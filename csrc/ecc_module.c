/* ecc_module.c */

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include "ecc_curve.h"
#include "ecc_point.h"

static PyModuleDef ecc_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "ecc._core",
    .m_doc = "Elliptic curve arithmetic over prime fields",
    .m_size = -1,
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
