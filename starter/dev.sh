#!/usr/bin/env bash
# Run a command inside the Guard Linux build container.
#
#   ./dev.sh                 interactive shell in the container
#   ./dev.sh make test       build and run the test suite
#   ./dev.sh --rebuild ...   rebuild the image first (e.g. after editing the Dockerfile)
#
# The starter/ directory is mounted at /work, so edits on the host are seen
# immediately and build output lands in starter/build/ on the host.
set -euo pipefail

IMAGE=sss-guard
PLATFORM=linux/amd64   # x86-64, same as the course Kali VM
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

if ! command -v docker >/dev/null 2>&1; then
    echo "dev.sh: docker not found; install Docker Desktop first" >&2
    exit 1
fi

if [ "${1-}" = "--rebuild" ] || ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    [ "${1-}" = "--rebuild" ] && shift
    docker build --platform "$PLATFORM" -t "$IMAGE" "$here"
fi

tty_flags=()
[ -t 0 ] && [ -t 1 ] && tty_flags=(-it)

# Run as the host user so files in build/ are not owned by root on Linux hosts.
# --cap-add/--security-opt let gdb use ptrace inside the container.
# ${arr[@]+...} keeps macOS's bash 3.2 happy with an empty array under set -u.
exec docker run --rm ${tty_flags[@]+"${tty_flags[@]}"} \
    --platform "$PLATFORM" \
    --user "$(id -u):$(id -g)" \
    --cap-add=SYS_PTRACE --security-opt seccomp=unconfined \
    --ulimit core=0 \
    -v "$here":/work -w /work \
    "$IMAGE" "$@"
