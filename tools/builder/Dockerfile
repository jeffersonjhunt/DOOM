# The image One Off Doom's gate runs in on the fleet's Actions runner (the workflow is
# .gitea/workflows/gate.yaml; the runbook is README.md, beside this file). It began as the sdlc skill's
# `forge.py gate init` starter; what follows the starter's list is DOOM's.
#
# WHAT DOOM'S GATE NEEDS (`python3 -I tools/testmap.py --gate make`, every category), and what needs it:
#   make, gcc, libc6-dev             the Makefile; the host build, tools/mkoowad.c and tools/mkmusic/ (HOSTCC)
#   lame                             the card's music: tools/mkmusic.py encodes each song with it (D9). Every
#                                    category that starts a card builds one, so every one but static needs it
#   patch                            tools/ref/goldens.sh puts tools/ref/ref.patch on id's source
#   the OO-2 SDK, in /opt/oo2-sdk    OO2SDK: oocc, the linker, the card's tools and the emulator. The version
#                                    the README pins, for SDK_PLATFORM (a job's is linux-x86_64)
#   id's source, in /opt/doom/ref    DOOM_REF_SRC: linuxdoom-1.10 as id released it, which is the repository's
#                                    commit tools/ref/REF. A job's clone is one commit with no history, so
#                                    goldens.sh cannot take it from git there and takes it from here
#   a 32-bit x86 Debian with gcc,    DOOM_REF_ROOT: the reference build's machine (tools/ref/Dockerfile's, which
#   in /opt/doom/ref32               a desk runs in Docker). goldens.sh compiles and runs the reference inside
#                                    it with chroot, so a job needs no Docker and has none. An x86-64 host
#                                    runs it directly
#   debootstrap                      makes that folder, in this build only
#   /opt/doom/data/DOOM.WAD          DOOM_WAD_DIR: the WAD, fetched by gate-data.sh (below) and checked by
#                                    tools/wadcheck.py. The Makefile links private/DOOM.WAD to it in a checkout
#                                    that has none
#   awscli, wget                     gate-data.sh's client, used in that one RUN and nowhere else; the SDK's
#                                    download
# LANG=C.UTF-8 (the base's libc has it; no package): the tools' messages read as UTF-8, as at a desk.
# git's system-wide safe.directory: a job's clone is root's and the job is root, but a clone made by another user
# must still be readable (testmap's self-test asks git for the files).
#
# THE OUTSIDE DOWNLOADS, each made here and none in a run, and how each is pinned:
#   Debian's packages                the archive's state at SNAPSHOT (below): trixie's for the image, bookworm's
#                                    for the 32-bit folder
#   the OO-2 SDK                     its version, and the archive's SHA-256 written below for each platform
#   id's source                      its repository at the commit ID_COMMIT (THIRD-PARTY.md names it)
# The image files (`gate init --image-file`; the tag covers each): tools/builder/gate-data.sh and
# tools/wadcheck.py.
#
# THE WAD IS NEVER PUBLISHED (CLAUDE.md): it is in no file of the repository. It comes from where the
# repository's variable GATE_DATA says, in one RUN, with that variable and a read-only key as BuildKit secrets
# (files under /run/secrets for that RUN alone: in no layer, no argument, no ENV), by gate-data.sh, whose fetch
# is silent; then its size and MD5 are checked. A build that was given no secrets fails there with one line. A
# desk try of everything else: `docker build --build-arg PRIVATE_DATA=skip`; that image has no WAD, and a test
# that needs it fails, as anywhere. The image with the WAD in it stays in the registry's project `ci`: it is
# never pushed anywhere else.
#
# WHAT A GATE IMAGE MUST CONTAIN, whatever else the project adds:
#   git and CA certificates          the checkout
#   python3                          the mark on the commit (standard library only)
#   sh, coreutils, and util-linux's  the gate step: `flock -w` is the wait in the host's lock's own queue.
#   flock, which has -w              Debian's base image has them. With a flock that has no -w (busybox's) the
#                                    job still runs but waits by tries, which queued gate.sh runs can starve.
# THIS FILE IS WHERE A PROJECT'S TOOLS GO: nothing is added to the fleet's gate tool, its image or a build host
# for one project's needs. Everything the gate needs is in this image: a job gets nothing else but the
# repository.
#
# AN OUTSIDE DOWNLOAD IS PINNED AND MADE HERE, when the image is built, not in each run: a version, a commit or
# a checksum that the RUN checks. No source is banned; an unpinned one is. (The gate's test asks someone to look
# at each new URL or dotted name in this file: URLS_HERE and SAYABLE_HERE in it.)
#
# THE IMAGE'S TAG covers everything the build reads: this file, each image file (above) and GATE_DATA's text
# (its SHA-256; the text is in no log). So a change to any of them, a comment here too, is a new tag and one
# build, made with --no-cache because of the data, so it takes the time of a whole build. The image files are
# the build's whole context: nothing else of the repository can be copied in, and this file has one FROM, and
# no mount but the three secrets' (the gate's test holds that). New data under the same GATE_DATA text is not
# seen: the text's first line carries a version word, and it is changed. No Docker in a job: none is installed.
#
# How far it is pinned:
# - the base, by digest, through the build argument BASE. Its default is the public reference (Debian 13, trixie,
#   the slim variant; the digest is the multi-platform index), so this file builds anywhere as it is and names
#   no registry. The workflow's build gives `--build-arg BASE=<the registry>/ci/<the text after ARG BASE=>`: the
#   registry's own copy of the same manifest, so the digest is the same and docker checks it. It reads that text
#   with sed, so: ONE `ARG BASE=` line, at the start of a line, with no quotes, and one `FROM ${BASE}`. There is
#   no fall-back to Docker Hub: a base that is not in the registry's `ci` fails the build. To move to a new
#   digest, have it copied there first (the runbook says how), then change the line;
# - every Debian package, by the archive's state at one moment: apt and debootstrap read only snapshot.debian.org
#   at SNAPSHOT, so the same file installs the same versions for as long as that service keeps the moment. No
#   version is written out package by package; the moment fixes them all, the dependencies included;
# - not pinned: the snapshot service, the assets site and id's repository being there. Without one a build fails;
#   it never falls back.
# To move to newer packages, change SNAPSHOT (and the base's digest to one from about the same day).

ARG BASE=debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979
FROM ${BASE}

ARG SNAPSHOT=20261226T000000Z
ARG DEBIAN_FRONTEND=noninteractive
# The base has no CA certificates yet, so the archive is read over plain HTTP: apt checks every index against
# Debian's signing keys, which are in the base. A snapshot's indexes are past their Valid-Until by design.
RUN rm -f /etc/apt/sources.list.d/* /etc/apt/sources.list \
    && printf '%s\n' \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie main" \
        "deb http://snapshot.debian.org/archive/debian/$SNAPSHOT trixie-updates main" \
        "deb http://snapshot.debian.org/archive/debian-security/$SNAPSHOT trixie-security main" \
        > /etc/apt/sources.list \
    && apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update \
    && apt-get install -y --no-install-recommends \
        git ca-certificates python3 \
        make gcc libc6-dev lame patch wget awscli debootstrap \
    && rm -rf /var/lib/apt/lists/* \
    && git config --system --add safe.directory '*'
ENV LANG=C.UTF-8

# The OO-2 SDK: the version the README pins, from the public assets site, as docs/BUILD.md tells anyone to fetch
# it, checked against the sum written here. SDK_PLATFORM is linux-x86_64 for the runner's hosts; a desk try on an
# ARM machine gives `--build-arg SDK_PLATFORM=linux-arm64`. A new version is a new SDK_VERSION and its two sums.
ARG SDK_VERSION=0.10.0
ARG SDK_PLATFORM=linux-x86_64
RUN case "$SDK_VERSION-$SDK_PLATFORM" in \
        0.10.0-linux-x86_64) sum=c3e1775cad4b2f2fc4cc607fcc5c860f3935b58c362525d58755891f4b5e61fa ;; \
        0.10.0-linux-arm64) sum=f718b0034274e41f51e8a769cf7a2a5f47c6174bf9a481363a79637f7af9f36c ;; \
        *) echo "sdk: no sum is written here for $SDK_VERSION-$SDK_PLATFORM"; exit 1 ;; \
    esac \
    && f=oo2-sdk-$SDK_VERSION-$SDK_PLATFORM.tar.gz \
    && wget -q -O "/tmp/$f" "https://assets.oneoffendeavors.com/oo-2/sdk/$SDK_VERSION/$f" \
    && echo "$sum  /tmp/$f" | sha256sum -c - \
    && mkdir -p /opt/oo2-sdk \
    && tar -xzf "/tmp/$f" -C /opt/oo2-sdk --strip-components 1 --no-same-owner \
    && rm "/tmp/$f" \
    && grep -qxF "OO-2 SDK $SDK_VERSION, $SDK_PLATFORM" /opt/oo2-sdk/VERSION.txt \
    && /opt/oo2-sdk/bin/cc65 --version
ENV OO2SDK=/opt/oo2-sdk

# id's source, for the reference build: linuxdoom-1.10 at the commit THIRD-PARTY.md names, laid out as the
# repository imported it (as doom/, with id's licence, without id's CVS folder): what `git archive` of
# tools/ref/REF gives at a desk.
ARG ID_COMMIT=a77dfb96cb91780ca334d0d4cfd86957558007e0
RUN git init -q /tmp/id && cd /tmp/id \
    && git fetch -q --depth 1 https://github.com/id-Software/DOOM.git "$ID_COMMIT" \
    && git -c advice.detachedHead=false checkout -q --detach FETCH_HEAD \
    && test "$(git rev-parse HEAD)" = "$ID_COMMIT" \
    && mkdir -p /opt/doom/ref \
    && cp -R linuxdoom-1.10 /opt/doom/ref/doom \
    && rm -rf /opt/doom/ref/doom/CVS \
    && cp LICENSE.TXT /opt/doom/ref/doom/LICENSE.TXT \
    && cd / && rm -rf /tmp/id
ENV DOOM_REF_SRC=/opt/doom/ref

# The reference build's machine: 32-bit x86 Debian 12 (bookworm) with gcc, as tools/ref/Dockerfile's, in a folder.
# tools/ref/goldens.sh runs the reference inside it with chroot.
RUN debootstrap --arch=i386 --variant=minbase --include=gcc,libc6-dev bookworm /opt/doom/ref32 \
        "http://snapshot.debian.org/archive/debian/$SNAPSHOT" > /tmp/debootstrap.log 2>&1 \
        || { tail -n 30 /tmp/debootstrap.log; tail -n 30 /opt/doom/ref32/debootstrap/debootstrap.log; exit 1; } \
    && rm -rf /tmp/debootstrap.log /opt/doom/ref32/var/cache/apt/archives/*.deb /opt/doom/ref32/var/lib/apt/lists/* \
    && chroot /opt/doom/ref32 gcc -dumpmachine | grep -qx i686-linux-gnu
ENV DOOM_REF_ROOT=/opt/doom/ref32

# The WAD (above): fetched from where GATE_DATA says, then checked by size and MD5.
ENV DOOM_WAD_DIR=/opt/doom/data
COPY tools/builder/gate-data.sh tools/wadcheck.py /opt/doom/
ARG PRIVATE_DATA=fetch
RUN --mount=type=secret,id=CI_DATA_KEY_ID --mount=type=secret,id=CI_DATA_KEY --mount=type=secret,id=GATE_DATA \
    sh /opt/doom/gate-data.sh "$PRIVATE_DATA" /opt/doom/data
