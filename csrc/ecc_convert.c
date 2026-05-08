#include "ecc_convert.h"

#include <string.h>

int ecc_py_to_mpz(PyObject *obj, mpz_t out) {
    PyObject *str_obj = PyObject_Str(obj);
    if (!str_obj) {
        return -1;
    }

    const char *s = PyUnicode_AsUTF8(str_obj);
    if (!s) {
        Py_DECREF(str_obj);
        return -1;
    }

    int rc = mpz_set_str(out, s, 10);

    Py_DECREF(str_obj);

    if (rc != 0) {
        PyErr_SetString(PyExc_TypeError, "expected integer-convertible object");
        return -1;
    }

    return 0;
}

PyObject *ecc_mpz_to_py(const mpz_t x) {
    char *s = mpz_get_str(NULL, 10, x);
    if (!s) {
        return PyErr_NoMemory();
    }

    PyObject *res = PyLong_FromString(s, NULL, 10);

    void (*freefunc)(void *, size_t);
    mp_get_memory_functions(NULL, NULL, &freefunc);
    freefunc(s, strlen(s) + 1);

    return res;
}
