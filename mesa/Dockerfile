FROM debian:trixie
RUN apt-get update && apt-get install -y --no-install-recommends clang-19 libclang-19-dev libclang-cpp19-dev llvm-19-dev lld-19 libclc-19-dev libclc-19 libllvmspirvlib-19-dev spirv-tools meson ninja-build pkg-config python3-mako python3-yaml python3-packaging bison flex gcc g++ glslang-tools git ca-certificates zlib1g-dev libzstd-dev libexpat1-dev libdrm-dev libelf-dev file \
	&& rm -rf /var/lib/apt/lists/*
ENV PATH=/usr/lib/llvm-19/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
