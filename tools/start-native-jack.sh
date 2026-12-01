#!/bin/bash
# Invoked as the build user inside the project amd64 chroot.
set -euo pipefail
cd /src
# The Lima VM lends its ARM64 Java 8 to the chroot; on an x86-64 host the
# chroot runs AOSP's own x86 JDK natively (provision-native-jack.sh).
if [[ "$(uname -m)" == x86_64 ]]; then
  jvm=/src/prebuilts/jdk/jdk8/linux-x86 jvm_arch=amd64
else
  jvm=/usr/lib/jvm/java-8-openjdk-arm64 jvm_arch=aarch64
fi
test -x "$jvm/bin/java"
export PATH="$jvm/bin:$PATH"
export JACK_SERVER_VM_ARGUMENTS="-Dfile.encoding=UTF-8 -XX:+TieredCompilation -Xmx3g"
if [[ ! -d /home/builder/.jack-server ]]; then
  prebuilts/sdk/tools/jack-admin install-server \
    prebuilts/sdk/tools/jack-launcher.jar prebuilts/sdk/tools/jack-server-4.11.ALPHA.jar
fi
# Preserve an incomplete installation for diagnosis; never replace its keys.
test -s /home/builder/.jack-server/server.jks
test -s /home/builder/.jack-server/client.jks
python3 /port/tools/patch-jack-tls.py \
  prebuilts/sdk/tools/jack-server-4.11.ALPHA.jar \
  /home/builder/.jack-server/server-1.jar /build-share/logs/jack-tls-patch.json
# A persistent compiler daemon must not retain the enclosing build's lock.
prebuilts/sdk/tools/jack-admin start-server 9>&-
prebuilts/sdk/tools/jack-admin server-stat > /build-share/logs/jack-server-stat.txt
grep -q "os.arch: $jvm_arch" /build-share/logs/jack-server-stat.txt || {
  echo "The existing Jack server is not native $jvm_arch; stop that build service before retrying." >&2
  exit 1
}
