FROM python:3.12-slim

RUN apt-get update && apt-get install -y \
    build-essential \
    libgmp-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY . .

RUN python -m pip install --upgrade pip setuptools wheel
RUN pip install -e .
RUN pip install pytest

CMD ["pytest", "-q"]
