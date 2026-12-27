# Build ARNOTES.g3a for Casio fx-CG50 using fxSDK + gint prebuilt image.
#
# Quick build & extract binary:
#   docker build --target export --output dist .
# Or mount current folder:
#   docker run --rm -v "${PWD}:/work" -w /work ghcr.io/therainbowphoenix/gint-docker:main fxsdk build-cg

FROM ghcr.io/therainbowphoenix/gint-docker:main AS builder

WORKDIR /work
COPY . /work

# Clean any stale build dir and compile for fx-CG50
RUN rm -rf build-cg \
    && fxsdk build-cg \
    && test -f ARNOTES.g3a \
    && echo "=== Memory usage (ELF sections) ===" \
    && (sh-elf-size build-cg/arnotes || true) \
    && echo "=== Output binary ===" \
    && ls -lh ARNOTES.g3a

# Export stage: extracts only ARNOTES.g3a and sample/test_ar.txt
FROM scratch AS export
COPY --from=builder /work/ARNOTES.g3a /ARNOTES.g3a
COPY --from=builder /work/sample/test_ar.txt /test_ar.txt
