FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        can-utils \
        iproute2 \
        python3 \
        python3-venv \
        git \
    && rm -rf /var/lib/apt/lists/*

# Python environment outside the project folder, so mounting the
# project from the host never hides it.
RUN python3 -m venv /opt/venv \
    && /opt/venv/bin/pip install --no-cache-dir cantools
ENV PATH="/opt/venv/bin:$PATH"

WORKDIR /workspace
CMD ["bash"]