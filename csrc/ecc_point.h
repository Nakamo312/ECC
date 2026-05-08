#ifndef ECC_POINT_H
#define ECC_POINT_H

#include <Python.h>
#include <gmp.h>
#include "ecc_curve.h"

typedef struct {
    PyObject_HEAD
    CurveObject *curve;
    mpz_t x;
    mpz_t y;
    int infinity;
} PointObject;

extern PyTypeObject PointType;

int ecc_point_register(PyObject *module);

PointObject *ecc_point_new(CurveObject *curve, const mpz_t x, const mpz_t y, int infinity);
#endif
