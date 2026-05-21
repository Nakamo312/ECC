#ifndef ECC_POINT_H
#define ECC_POINT_H

#include <Python.h>
#include <gmp.h>
#include "ecc_curve.h"

typedef struct {
    PyObject_HEAD
    CurveObject *curve;
    mpz_t X;
    mpz_t Y;
    mpz_t Z;
    int infinity;
} PointObject;

extern PyTypeObject PointType;

int ecc_point_register(PyObject *module);

PointObject *ecc_point_new(CurveObject *curve, const mpz_t x, const mpz_t y, int infinity);

PointObject *ecc_point_new_jacobian(
    CurveObject *curve,
    const mpz_t X,
    const mpz_t Y,
    const mpz_t Z,
    int infinity
);

int ecc_point_to_affine(PointObject *P, mpz_t x, mpz_t y);

PointObject *ecc_point_add_raw(PointObject *P, PointObject *Q);

PointObject *ecc_point_double_raw(PointObject *P);

PointObject *ecc_point_mul_binary_raw(PointObject *P, const mpz_t n);

PointObject *ecc_point_mul_ternary_raw(PointObject *P, const mpz_t n);

#endif
