FROM debian:bookworm-slim AS builder
ARG LLAMA_COMMIT=9d262f4bad0d37838100133537aaf0a83835ed12
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates git cmake g++ make
WORKDIR /src
RUN git init && git remote add origin https://github.com/ggml-org/llama.cpp.git \
    && git fetch --depth=1 origin "$LLAMA_COMMIT" && git checkout --detach FETCH_HEAD \
    && test "$(git rev-parse HEAD)" = "$LLAMA_COMMIT"
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
    -DGGML_NATIVE=OFF -DGGML_OPENMP=OFF -DLLAMA_CURL=OFF \
    && cmake --build build --target llama-server --parallel 2

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl \
    && rm -rf /var/lib/apt/lists/* && mkdir /models && chown 10001:10001 /models
COPY --from=builder /src/build/bin/llama-server /usr/local/bin/
COPY deploy/iri/download-model.sh /usr/local/bin/download-model
USER 10001:10001
