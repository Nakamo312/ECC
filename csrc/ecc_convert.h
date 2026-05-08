#ifndef ECC_CONVERT_H
#define ECC_CONVERT_H

#include <Python.h>
#include <gmp.h>

int ecc_py_to_mpz(PyObject *obj, mpz_t out);
PyObject *ecc_mpz_to_py(const mpz_t x);

#endif
