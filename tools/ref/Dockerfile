# The reference build's machine: 32-bit x86 Linux with gcc, the platform id's linuxdoom was written for.
# Pinned: bookworm-slim's digest when the goldens were first made (2026-12-18), so its gcc doesn't move underneath.
FROM i386/debian:bookworm-slim@sha256:87fa5756330f51ed9521e8016d565d35c46ed4c492985f2d76d38ffe490da7c5
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends gcc libc6-dev >/dev/null \
    && rm -rf /var/lib/apt/lists/*
