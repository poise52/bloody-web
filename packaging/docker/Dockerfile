FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
ARG BLOOD_VERSION=0.0.26
ENV BLOOD_VERSION=${BLOOD_VERSION}

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        clang \
        curl \
        git \
        libgtk-3-dev \
        libsoup-3.0-dev \
        libwebkit2gtk-4.1-dev \
        pkg-config \
        xz-utils \
    && rm -rf /var/lib/apt/lists/*

RUN curl -fsSL https://deb.nodesource.com/setup_22.x -o /tmp/nodesource_setup.sh \
    && bash /tmp/nodesource_setup.sh \
    && apt-get install -y --no-install-recommends nodejs \
    && rm -rf /var/lib/apt/lists/* /tmp/nodesource_setup.sh

RUN curl -fsSL "https://raw.githubusercontent.com/anomalyco/blood/v${BLOOD_VERSION}/tools/install/install.sh" \
    | sh -s -- --version "${BLOOD_VERSION}" \
    && ln -sf /root/.blood/bin/blood /usr/local/bin/blood

RUN curl -fsSL https://bun.sh/install | BUN_INSTALL=/usr/local bash \
    && npm install -g pnpm \
    && bun --version \
    && pnpm --version

ENV PATH="/root/.blood/bin:/usr/local/bin:${PATH}"
WORKDIR /workspace
CMD ["bash"]
