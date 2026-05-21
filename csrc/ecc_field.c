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

int ecc_field_is_probable_prime(const mpz_t p) {
    return mpz_probab_prime_p(p, 25) != 0;
}

int ecc_field_legendre(const mpz_t a, const mpz_t p) {
    mpz_t x, exp, res;
    mpz_inits(x, exp, res, NULL);

    ecc_field_mod(x, a, p);

    if (mpz_sgn(x) == 0) {
        mpz_clears(x, exp, res, NULL);
        return 0;
    }

    mpz_sub_ui(exp, p, 1);
    mpz_fdiv_q_2exp(exp, exp, 1);
    mpz_powm(res, x, exp, p);

    int value;
    if (mpz_cmp_ui(res, 1) == 0) {
        value = 1;
    } else {
        value = -1;
    }

    mpz_clears(x, exp, res, NULL);
    return value;
}

int ecc_field_sqrt(mpz_t r, const mpz_t a, const mpz_t p) {
    mpz_t n;
    mpz_init(n);
    ecc_field_mod(n, a, p);

    if (mpz_sgn(n) == 0) {
        mpz_set_ui(r, 0);
        mpz_clear(n);
        return 1;
    }

    if (ecc_field_legendre(n, p) != 1) {
        mpz_clear(n);
        return 0;
    }

    if (mpz_tstbit(p, 0) && mpz_tstbit(p, 1)) {
        mpz_t exp;
        mpz_init(exp);
        mpz_add_ui(exp, p, 1);
        mpz_fdiv_q_2exp(exp, exp, 2);
        mpz_powm(r, n, exp, p);
        mpz_clear(exp);
        mpz_clear(n);
        return 1;
    }

    mpz_t q, z, c, x, t, b, exp, tmp;
    mpz_inits(q, z, c, x, t, b, exp, tmp, NULL);

    mpz_sub_ui(q, p, 1);
    unsigned long s = 0;
    while (mpz_even_p(q)) {
        mpz_fdiv_q_2exp(q, q, 1);
        s++;
    }

    mpz_set_ui(z, 2);
    while (ecc_field_legendre(z, p) != -1) {
        mpz_add_ui(z, z, 1);
    }

    mpz_powm(c, z, q, p);

    mpz_add_ui(exp, q, 1);
    mpz_fdiv_q_2exp(exp, exp, 1);
    mpz_powm(x, n, exp, p);
    mpz_powm(t, n, q, p);

    unsigned long m = s;

    while (mpz_cmp_ui(t, 1) != 0) {
        unsigned long i = 1;
        mpz_mul(tmp, t, t);
        ecc_field_mod(tmp, tmp, p);

        while (i < m && mpz_cmp_ui(tmp, 1) != 0) {
            mpz_mul(tmp, tmp, tmp);
            ecc_field_mod(tmp, tmp, p);
            i++;
        }

        if (i == m) {
            mpz_clears(q, z, c, x, t, b, exp, tmp, n, NULL);
            return 0;
        }

        mpz_set(b, c);
        for (unsigned long j = 0; j < m - i - 1; j++) {
            mpz_mul(b, b, b);
            ecc_field_mod(b, b, p);
        }

        mpz_mul(x, x, b);
        ecc_field_mod(x, x, p);

        mpz_mul(c, b, b);
        ecc_field_mod(c, c, p);

        mpz_mul(t, t, c);
        ecc_field_mod(t, t, p);

        m = i;
    }

    mpz_set(r, x);
    mpz_clears(q, z, c, x, t, b, exp, tmp, n, NULL);
    return 1;
}

void ecc_int_sqrt_floor(mpz_t r, const mpz_t n) {
    mpz_sqrt(r, n);
}

void ecc_int_sqrt_ceil(mpz_t r, const mpz_t n) {
    mpz_t sq;
    mpz_init(sq);

    mpz_sqrt(r, n);
    mpz_mul(sq, r, r);

    if (mpz_cmp(sq, n) < 0) {
        mpz_add_ui(r, r, 1);
    }

    mpz_clear(sq);
}
