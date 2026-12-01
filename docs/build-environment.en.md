# Build environment

Korean: [build-environment.md](build-environment.md)

How the images of this repository are built from nothing. The build runs in readom's build-VM layout; any x86-64 Linux that reproduces its paths and host name works, and this page describes a Docker container doing that, as used for koa1-dev39 to dev42.

## 1. The container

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

## 2. Inputs

| Input | Where | Checked by |
|---|---|---|
| Amazon's GPL source, `linux-3.0.35.tar.gz` | `/mnt/kernel-inputs/amazon-5.16.2.1.1` | `source-lock.json` kernel.member_sha256 |
| AOSP GCC 4.9 | `/mnt/build-share/toolchains/aosp-arm-gcc49-0390252.tar.gz` | by content, `tools/ensure-toolchain.py` (googlesource regenerates the archive) |
| backports 4.4.2-1 | `/mnt/build-share/backports` | SHA-256 and kernel.org signature |
| zstd 1.5.6, CA bundle | `/mnt/build-share/third-party` | `source-lock.json` |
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

`tools/sync-aosp.sh` fetches android-8.1.0_r81 as `config/aosp-8.1.0_r81-resolved.xml` pins it (about 18 minutes and 32 GB).

## 4. The x86 chroot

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

## 5. Signing keys

```bash
# as root, once; keep an offline copy of the directory
bash /mnt/port/tools/make-release-keys.sh /srv/aosp-x86/release-keys
chown -R builder:builder /srv/aosp-x86/release-keys
```

- The keys never go into the repository; the build reads them from `/release-keys` inside the chroot.
- Keep using the same keys: a build signed with other keys resets the system settings and takes the installed applications' permissions away (see the README).

## 6. The stock kernel tree

The handover module is built against the published kernel configured exactly as the Kindle's own kernel. Without this tree the entry fails at `boot/build_module.py` with "linux-stock: No such file".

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

- Only `CONFIG_FB_MXC_EINK_REAGL` differs from the device's config after `oldnoconfig`; that is expected.

## 7. Building

```bash
bash /mnt/port/tools/build-duet.sh koa1-dev42          # userdebug, for testing
bash /mnt/port/tools/build-duet.sh koa1-dev42 user     # release build, signed with /release-keys
```

- The results are `/mnt/build-share/entry-VERSION/launcher/Readom.sh` and `/mnt/build-share/payload-VERSION/readom-system-VERSION.img.zst`.
- Copy both to the Kindle's `documents/` and compare their SHA-256 with the originals before tapping Readom.

## 8. Where it gets stuck

- "Run inside the lima-duet build VM": the host name or the user is not the expected one.
- "Compiler archive content does not match": a different toolchain revision; fetch the one in `source-lock.json`.
- "The recorded patch series differs": a kernel patch changed after its tree was made; delete `/home/builder/duet-build/linux-android-core` and build again.
- "Patch does not match pinned source": an AOSP project is not at its pinned revision or was edited by hand.
- The chroot reports missing mounts after a container restart: run `tools/provision-aosp-chroot.sh` again.
