from setuptools import setup, Extension

setup(
    name="ecc",
    version="0.1.0",
    packages=["ecc"],
    ext_modules=[
        Extension(
            "ecc._core",
            sources=[
                "csrc/ecc_module.c",
                "csrc/ecc_curve.c",
                "csrc/ecc_point.c",
                "csrc/ecc_convert.c",
                "csrc/ecc_field.c",
            ],
            libraries=["gmp"],
        )
    ],
)
