# Linux build environment for Guard.
#
# Guard relies on ELF/glibc features (__executable_start, _etext,
# dl_iterate_phdr, -no-pie), so it only builds on Linux. This image gives
# every team member the same x86-64 Linux toolchain, on macOS (including
# Apple Silicon, via emulation), Windows and Linux.
#
# Use it through ./dev.sh rather than calling docker directly.
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        build-essential gdb valgrind \
        python3 python3-venv \
 && rm -rf /var/lib/apt/lists/*

# tree-sitter for guardcc, at the versions pinned in the starter code.
# A venv avoids Ubuntu's "externally managed environment" pip restriction.
COPY rewriter/requirements.txt /tmp/requirements.txt
RUN python3 -m venv /opt/venv \
 && /opt/venv/bin/pip install --no-cache-dir -r /tmp/requirements.txt \
 && rm /tmp/requirements.txt
ENV PATH="/opt/venv/bin:${PATH}"

WORKDIR /work
CMD ["bash"]
