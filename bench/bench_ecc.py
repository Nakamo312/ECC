import time
import ecc


def bench(name, fn, rounds):
    start = time.perf_counter()

    for _ in range(rounds):
        fn()

    total = time.perf_counter() - start
    avg = total / rounds

    print(f"{name:<34} rounds={rounds:<8} total={total:.6f}s avg={avg:.9f}s")


def small_curve_bench():
    E = ecc.Curve(17, 2, 2)

    P = E.point(5, 1)
    Q = E.point(6, 3)
    O = E.infinity()

    print("Small curve benchmark")
    print(E)
    print("p bits:", E.p.bit_length())
    print()

    bench("create point", lambda: E.point(5, 1), 100_000)
    bench("negation -P", lambda: -P, 100_000)
    bench("addition P + Q", lambda: P + Q, 100_000)
    bench("doubling P + P", lambda: P + P, 100_000)
    bench("add infinity P + O", lambda: P + O, 100_000)


def secp256k1_bench():
    p = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFC2F
    a = 0
    b = 7

    gx = 0x79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798
    gy = 0x483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8

    E = ecc.Curve(p, a, b)
    G = E.point(gx, gy)
    G2 = G + G
    O = E.infinity()
    n = 0xA54FF53A5F1D36F1A5C2E421E0C5C81F7A83F3C4E7D2A187A46B62D90E1B7A35

    print()
    print("secp256k1 benchmark")
    print("p bits:", E.p.bit_length())
    print()

    bench("create point G", lambda: E.point(gx, gy), 50_000)
    bench("negation -G", lambda: -G, 100_000)
    bench("doubling G + G", lambda: G + G, 50_000)
    bench("addition G + 2G", lambda: G + G2, 50_000)
    bench("add infinity G + O", lambda: G + O, 100_000)
    bench("binary scalar n * G", lambda: G.mul_binary(n), 1_000)
    bench("ternary scalar n * G", lambda: G.mul_ternary(n), 1_000)


def main():
    small_curve_bench()
    secp256k1_bench()


if __name__ == "__main__":
    main()
