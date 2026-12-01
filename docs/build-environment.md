# 빌드 환경

English: [build-environment.en.md](build-environment.en.md)

이 저장소의 이미지를 처음부터 빌드하는 방법입니다. 빌드는 readom 빌드 VM의 배치를 따릅니다. 같은 경로와 호스트명을 재현한 x86-64 Linux면 어디서든 되고, 이 문서는 koa1-dev39부터 dev42까지 쓴 Docker 컨테이너 방식을 설명합니다.

## 1. 컨테이너

```dockerfile
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN dpkg --add-architecture i386 && apt-get update && apt-get install -y --no-install-recommends \
    build-essential gcc-arm-linux-gnueabi binutils-arm-linux-gnueabi git ca-certificates curl bison flex \
    libssl-dev libncurses-dev u-boot-tools bc python3 xz-utils cpio rsync file sudo debootstrap zstd \
    e2fsprogs device-tree-compiler python3-pip unzip zip patch procps locales qemu-system-arm \
    gnupg kmod dwarves python3-pil qemu-user-static dosfstools gperf libc6-i386 lib32stdc++6 lib32gcc-s1 \
 && rm -rf /var/lib/apt/lists/* \
 && locale-gen en_US.UTF-8 && useradd -m -u 1000 -s /bin/bash builder \
 && echo 'builder ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/builder
ENV LANG=en_US.UTF-8
```

```bash
W=/path/to/work          # any directory with ~200 GB free
mkdir -p $W/{port,kernel-inputs/amazon-5.16.2.1.1,build-share/toolchains,build-share/logs,home,srv}
docker build -t kindle-oasis-oreo-build -f Dockerfile .
sudo chown 1000:1000 $W/home $W/build-share $W/kernel-inputs $W/srv
rsync -a --delete --exclude .git ./ $W/port/       # this repository, after tools/fetch-prebuilts.py
docker run -d --name duet-build --hostname lima-duet --privileged --memory 12g \
  -v $W/port:/mnt/port:ro -v $W/kernel-inputs:/mnt/kernel-inputs -v $W/build-share:/mnt/build-share \
  -v $W/home:/home/builder -v $W/srv:/srv kindle-oasis-oreo-build sleep infinity
```

## 2. 입력 파일

| 입력 | 위치 | 검증 |
|---|---|---|
| Amazon GPL 소스 `linux-3.0.35.tar.gz` | `/mnt/kernel-inputs/amazon-5.16.2.1.1` | `source-lock.json`의 kernel.member_sha256 |
| AOSP GCC 4.9 | `/mnt/build-share/toolchains/aosp-arm-gcc49-0390252.tar.gz` | 내용 기준, `tools/ensure-toolchain.py` (googlesource가 압축 파일을 매번 새로 만듦) |
| backports 4.4.2-1 | `/mnt/build-share/backports` | SHA-256과 kernel.org 서명 |
| zstd 1.5.6, CA 번들 | `/mnt/build-share/third-party` | `source-lock.json` |
| Go 1.10.8, musl 1.2.5 | `/mnt/build-share/toolchains` | `tools/build-test-libc.sh` |

```bash
# as builder inside the container
cd /mnt/kernel-inputs/amazon-5.16.2.1.1
curl -fLO https://kindledownloads.s3.amazonaws.com/Kindle_src_5.16.2.1.1_4097470002.tar.gz
tar -xzf Kindle_src_5.16.2.1.1_4097470002.tar.gz gplrelease/linux-3.0.35.tar.gz
mv gplrelease/linux-3.0.35.tar.gz . && rmdir gplrelease
cd /mnt/build-share/toolchains
curl -fL -o aosp-arm-gcc49-0390252.tar.gz https://android.googlesource.com/platform/prebuilts/gcc/linux-x86/arm/arm-linux-androideabi-4.9/+archive/0390252b6bcc6217966ade31d07f8b12f6f78f89.tar.gz
curl -fLO https://go.dev/dl/go1.10.8.linux-amd64.tar.gz
curl -fLO https://musl.libc.org/releases/musl-1.2.5.tar.gz && bash /mnt/port/tools/build-test-libc.sh
mkdir -p /mnt/build-share/backports && cd /mnt/build-share/backports
curl -fLO https://cdn.kernel.org/pub/linux/kernel/projects/backports/stable/v4.4.2/backports-4.4.2-1.tar.xz
curl -fLO https://cdn.kernel.org/pub/linux/kernel/projects/backports/stable/v4.4.2/backports-4.4.2-1.tar.sign
gpg --keyserver hkps://keyserver.ubuntu.com --recv-keys 8674A71F583D1332
xz -dc backports-4.4.2-1.tar.xz | gpg --verify backports-4.4.2-1.tar.sign -
T=/mnt/build-share/third-party
mkdir -p $T/zstd-1.5.6 $T/ca-bundle-2026-09-25
curl -fL -o $T/zstd-1.5.6/zstd-1.5.6.tar.gz https://github.com/facebook/zstd/releases/download/v1.5.6/zstd-1.5.6.tar.gz
curl -fL -o $T/ca-bundle-2026-09-25/cacert-2026-09-25.pem https://curl.se/ca/cacert-2026-09-25.pem
```

## 3. AOSP

```bash
# as root
curl -fL -o /usr/local/bin/repo https://storage.googleapis.com/git-repo-downloads/repo && chmod 755 /usr/local/bin/repo
ln -sf /usr/bin/python3 /usr/local/bin/python
# as builder
bash /mnt/port/tools/sync-aosp.sh
```

`tools/sync-aosp.sh`가 `config/aosp-8.1.0_r81-resolved.xml`에 고정된 대로 android-8.1.0_r81을 받습니다(약 18분, 32 GB).

## 4. x86 chroot

```bash
# as root
debootstrap --arch=amd64 --variant=minbase jammy /srv/aosp-x86 http://archive.ubuntu.com/ubuntu
echo "deb http://archive.ubuntu.com/ubuntu jammy main" > /srv/aosp-x86/etc/apt/sources.list
cp /etc/resolv.conf /srv/aosp-x86/etc/resolv.conf
chroot /srv/aosp-x86 apt-get update && chroot /srv/aosp-x86 apt-get install -y ca-certificates
mkdir -p /srv/aosp-x86/opt && tar -xzf /mnt/build-share/toolchains/go1.10.8.linux-amd64.tar.gz -C /tmp \
  && mv /tmp/go /srv/aosp-x86/opt/go1.10.8
# as builder; again after every container restart (it restores the bind mounts)
bash /mnt/port/tools/provision-aosp-chroot.sh
```

## 5. 서명 키

```bash
# as root, once; keep an offline copy of the directory
bash /mnt/port/tools/make-release-keys.sh /srv/aosp-x86/release-keys
chown -R builder:builder /srv/aosp-x86/release-keys
```

- 키는 저장소에 넣지 않습니다. 빌드는 chroot 안의 `/release-keys`에서 읽습니다.
- 같은 키를 계속 쓰세요. 다른 키로 서명한 빌드로 바꾸면 시스템 설정이 초기화되고 설치된 앱의 권한이 사라집니다(README 참고).

## 6. 순정 커널 트리

핸드오프 모듈은 공개 커널을 킨들 순정 커널과 똑같은 설정으로 맞춘 트리에 대고 빌드합니다. 이 트리가 없으면 설치 파일을 만들다가 `boot/build_module.py`에서 "linux-stock: No such file"로 멈춥니다.

```bash
# as builder; the device's kernel config: /proc/config.gz from the Kindle, or
# scripts/extract-ikconfig on the uImage at raw offset 0x141000 of an eMMC backup
B=/home/builder/duet-build; SRC=$B/linux-stock; O=/home/builder/loader-candidate-kernel-out-duet
mkdir -p $SRC $O
tar --no-same-owner -xzf /mnt/kernel-inputs/amazon-5.16.2.1.1/linux-3.0.35.tar.gz -C $SRC
python3 /mnt/port/tools/apply-patch-series.py $SRC /mnt/port/patches/*.patch && touch $SRC/.duet-source-verified
zcat config.gz > $O/.config        # or: cp stock-kernel.config $O/.config
export ARCH=arm CROSS_COMPILE=/home/builder/toolchains/aosp-arm-gcc49/bin/arm-linux-androidkernel- KCFLAGS='-fno-pic -fno-pie'
make -C $SRC O=$O oldnoconfig && make -C $SRC O=$O -j10 uImage modules
```

- `oldnoconfig` 뒤 기기 설정과 다른 것은 `CONFIG_FB_MXC_EINK_REAGL` 하나뿐이고, 정상입니다.

## 7. 빌드

```bash
bash /mnt/port/tools/build-duet.sh koa1-dev42          # userdebug, for testing
bash /mnt/port/tools/build-duet.sh koa1-dev42 user     # release build, signed with /release-keys
```

- 결과는 `/mnt/build-share/entry-VERSION/launcher/Readom.sh`와 `/mnt/build-share/payload-VERSION/readom-system-VERSION.img.zst`입니다.
- 둘 다 킨들의 `documents/`에 복사하고, Readom을 누르기 전에 원본과 SHA-256을 비교하세요.

## 8. 자주 걸리는 곳

- "Run inside the lima-duet build VM": 호스트명이나 사용자가 다릅니다.
- "Compiler archive content does not match": 툴체인 리비전이 다릅니다. `source-lock.json`에 있는 리비전을 받으세요.
- "The recorded patch series differs": 커널 트리를 만든 뒤 커널 패치가 바뀌었습니다. `/home/builder/duet-build/linux-android-core`를 지우고 다시 빌드합니다.
- "Patch does not match pinned source": AOSP 프로젝트가 고정된 리비전이 아니거나 손으로 고친 상태입니다.
- 컨테이너를 다시 시작한 뒤 chroot 마운트가 없다고 나오면 `tools/provision-aosp-chroot.sh`를 다시 실행합니다.
