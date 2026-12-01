# syntax=docker/dockerfile:1.7
#
# Commit image for esp-rainmaker: a host (non-ESP-IDF) build of the esp_rainmaker component's cloud /
# command message handlers with libFuzzer + ASan/UBSan (see mayhem/build.sh).
#
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile --build-arg COMMIT=$(git rev-parse HEAD) -t esp-rainmaker .
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# The component's IDF-registry dependencies (idf_component.yml), cached as pinned sources under
# /opt/toolchains/deps/<name>-<version>/src (SPEC §6.2 item 19) so build.sh runs offline:
# json_parser ~2.0 (+ its jsmn), json_generator ~2.1, esp_schedule ~1.3 (+ esp_daylight) from
# components.espressif.com, and rmaker_common (headers + the cmd_resp TLV parser) from git by commit.
USER root
# protobuf-c runtime for the component's pre-generated *.pb-c.c (static lib from apt).
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends libprotobuf-c-dev \
 && rm -rf /var/lib/apt/lists/*
RUN set -eux; D=/opt/toolchains/deps; mkdir -p "$D"; \
    fetch() { n="$1"; v="$2"; sum="$3"; \
      curl -fsSL -o /tmp/dep.zip "https://components-file.espressif.com/components/espressif/$n/$v/espressif__$n-v$v.zip"; \
      echo "$sum  /tmp/dep.zip" | sha256sum -c -; \
      mkdir -p "$D/$n-$v/src"; unzip -q /tmp/dep.zip -d "$D/$n-$v/src"; rm /tmp/dep.zip; }; \
    fetch json_parser    2.0.0 61305f917529462d8da645b767c3524840f1576fe64191f4675e1cf13d1e784e; \
    fetch json_generator 2.1.0 a7d9ae8464f98d6c34b1ed46ba47baa6e05c4e05f99b9aa7003bedeef8f67ac2; \
    fetch jsmn           1.2.0 8dd3fca531949d199370c2ca1bde2987d2e65d59ef753edb26bf5d2b371077e4; \
    fetch esp_schedule   1.3.3 aa1bd2c6a94d05a58b9c50acf81f4429bfa2a21b70657b46444986c511961257; \
    fetch esp_daylight   1.0.1 d503c2b2da32a6aad003dd010ee8eb35a320d9bc4aa3046949af79ff8b92c0a2; \
    RC=37d9cb9db80bccf76b09b6cf80413a390d17b7b4; R="$D/rmaker_common-37d9cb9/src"; mkdir -p "$R"; \
    git -C "$R" init -q; git -C "$R" fetch -q --depth 1 https://github.com/espressif/esp-rainmaker-common "$RC"; \
    git -C "$R" checkout -q FETCH_HEAD; test "$(git -C "$R" rev-parse HEAD)" = "$RC"; rm -rf "$R/.git"; \
    chmod -R a+rX,go-w "$D"

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi
RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
