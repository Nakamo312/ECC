#ifndef ECC_CURVE_H
#define ECC_CURVE_H

#include <Python.h>
#include <gmp.h>

typedef struct {
    PyObject_HEAD
    mpz_t p;
    mpz_t a;
    mpz_t b;
    int initialized;
} CurveObject;

extern PyTypeObject CurveType;

int ecc_curve_register(PyObject *module);

#endif
