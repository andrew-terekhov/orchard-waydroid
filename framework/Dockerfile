FROM debian:trixie
RUN apt-get update && apt-get install -y --no-install-recommends default-jre-headless curl ca-certificates && rm -rf /var/lib/apt/lists/*
RUN cd /opt && for t in smali baksmali; do curl -fsSLO https://github.com/baksmali/smali/releases/download/3.0.10/$t-3.0.10-fat-release.jar; done \
	&& printf '%s  %s\n' 32fa0e88a6c397b3922201adf5f3e534fbaed5a663c71d0c558c3ddce0af844a smali-3.0.10-fat-release.jar 37ae4a41a8886e15c20b8362fa4250f96bbdb55e1a608199ad8b5dff068b588f baksmali-3.0.10-fat-release.jar | sha256sum -c
