# The reference build's machine: 32-bit x86 Linux with gcc, the platform id's linuxdoom was written for.
FROM i386/debian:bookworm-slim
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends gcc libc6-dev >/dev/null \
    && rm -rf /var/lib/apt/lists/*
