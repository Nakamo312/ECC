#include "ecc_field.h"

void ecc_field_mod(mpz_t r, const mpz_t x, const mpz_t p) {
    mpz_mod(r, x, p);

    if (mpz_sgn(r) < 0) {
        mpz_add(r, r, p);
    }
}

int ecc_field_inv(mpz_t r, const mpz_t x, const mpz_t p) {
    mpz_t x_mod;
    mpz_init(x_mod);

    ecc_field_mod(x_mod, x, p);

    int ok = mpz_invert(r, x_mod, p) != 0;

    if (ok) {
        ecc_field_mod(r, r, p);
    }

    mpz_clear(x_mod);

    return ok;
}
