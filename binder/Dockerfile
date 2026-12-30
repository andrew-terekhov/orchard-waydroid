FROM debian:trixie
RUN apt-get update && apt-get install -y --no-install-recommends clang-19 lld-19 llvm-19 make flex bison bc libssl-dev libelf-dev python3 perl kmod cpio rsync xz-utils gcc libc6-dev ca-certificates \
	&& rm -rf /var/lib/apt/lists/*
ENV PATH=/usr/lib/llvm-19/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
