#ifndef ECC_FIELD_H
#define ECC_FIELD_H

#include <gmp.h>

void ecc_field_mod(mpz_t r, const mpz_t x, const mpz_t p);

int ecc_field_inv(mpz_t r, const mpz_t x, const mpz_t p);

int ecc_field_is_probable_prime(const mpz_t p);

int ecc_field_legendre(const mpz_t a, const mpz_t p);

int ecc_field_sqrt(mpz_t r, const mpz_t a, const mpz_t p);

void ecc_int_sqrt_floor(mpz_t r, const mpz_t n);

void ecc_int_sqrt_ceil(mpz_t r, const mpz_t n);

#endif
