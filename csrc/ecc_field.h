#ifndef ECC_FIELD_H
#define ECC_FIELD_H

#include <gmp.h>

void ecc_field_mod(mpz_t r, const mpz_t x, const mpz_t p);

int ecc_field_inv(mpz_t r, const mpz_t x, const mpz_t p);

#endif
