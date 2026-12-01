# 서드파티 구성 요소

릴리스에 들어가는 서드파티 구성 요소마다 버전, 라이선스, 소스 위치입니다. 버전의 기준은 `source-lock.json`과 `device/amazon/pw3/apps/prebuilts.json`이고, 저장소 안 파일의 라이선스는 `REUSE.toml`에 있으며 CI가 바뀔 때마다 `reuse lint`로 확인합니다. 영어판: `THIRD_PARTY.en.md`.

## 시스템 이미지(`readom-system-<버전>.img.zst`)

| 구성 요소 | 버전 | 라이선스 | 소스 |
|---|---|---|---|
| Android 오픈 소스 프로젝트(AOSP) | `android-8.1.0_r81` | 대부분 Apache-2.0, 프로젝트마다 자기 `NOTICE`가 기준 | https://android.googlesource.com , 그리고 `patches/aosp-*` |
| 커널 모듈(이미지와 함께 `/vendor/lib/modules`에 설치) | Lab126 Linux 3.0.35(펌웨어 5.16.2.1.1의 GPL 소스) | GPL-2.0-only | Amazon의 GPL 소스 꾸러미, 그리고 `patches/android-core` |
| Android System WebView(Chromium) | 128.0.6613.88, 수정하지 않은 AOSP 프리빌트 | BSD-3-Clause 등; Blink는 LGPL-2.1 | Chromium 128.0.6613.88; LGPL 부분의 전체 소스는 릴리스와 함께 제공 |
| Android System WebView(Chromium), 선택 사항 | 138.0.7204.183, 이미지를 빌드하는 사람이 RIDI PAPER PRO의 패치로 직접 빌드; 넣었을 때만 128 대신 쓰며 이 저장소에는 없음 | BSD-3-Clause 등; Blink는 LGPL-2.1 | Chromium 138.0.7204.183; `device/amazon/pw3/apps/SystemWebViewM138/PW3-SOURCE.md`. 이것을 넣은 이미지를 배포하는 사람이 소스를 제공 |
| Noto Emoji(단색, AOSP의 컬러판 대신 `/system/fonts`에 설치) | google/fonts `8b0a1d0f`의 `ofl/notoemoji/NotoEmoji[wght].ttf`, 수정하지 않음 | OFL-1.1 | https://github.com/google/fonts ; `device/amazon/pw3/emoji/PW3-SOURCE.md` |
| 한국어 키보드(RidiKeyboard) | RIDI PAPER PRO의 LatinIME 패치 중 `java/lite/`, 수정하지 않음 | Apache-2.0 | https://github.com/INO-33/ridi-paper-pro-android-patches ; `device/amazon/pw3/apps/RidiKeyboard/PW3-SOURCE.md` |
| Browser2(RIDI PAPER PRO가 고친 AOSP 브라우저) | `patches/aosp-browser2/0001`, RIDI의 런처 아이콘은 뺌 | Apache-2.0 | https://github.com/INO-33/ridi-paper-pro-android-patches ; `patches/aosp-browser2/` |
| 리디바탕, 선택 사항 | 이미지를 빌드하는 사람이 넣음; 이 저장소에는 없음 | OFL-1.1 | `device/amazon/pw3/fonts/RIDIBATANG.md` |
| SwiftShader / Subzero | AOSP 8.1에 들어 있는 그대로 | Apache-2.0; Subzero는 NCSA | AOSP `external/swiftshader`, 그리고 `patches/aosp-swiftshader` |
| 잠자기 화면 삽화 | GPT 이미지 모델로 생성(2026-10-15) | Apache-2.0, 이 프로젝트와 함께; 생성 결과의 권리는 사용자에게(OpenAI 이용 약관) | `device/amazon/pw3/sleep/` |
| 홈 화면 아이콘 세 개(Material Symbols) | `@material-symbols/svg-400` 0.37.0의 채운 아이콘 세 개, 수정하지 않음; 검은 둥근 타일에 얹어 VectorDrawable로 변환 | Apache-2.0 | https://registry.npmjs.org/@material-symbols/svg-400 ; `device/amazon/pw3/launcher-icons/PW3-SOURCE.md` |

이미지의 "설정 > 정보 > 법률 정보"에 파일마다의 라이선스가 나옵니다.

## 진입점(`Readom.sh`)

| 구성 요소 | 버전 | 라이선스 | 소스 |
|---|---|---|---|
| Linux 커널(`zImage`) | Lab126 3.0.35 + 이 프로젝트의 패치 | GPL-2.0-only | 위와 같음 |
| 핸드오프 모듈, 로더, 도우미, 설치기 | 이 프로젝트 | GPL-2.0-only | `boot/`, `installer/` |
| 공개 initramfs의 AOSP 프로그램(`init` 등) | `android-8.1.0_r81` | Apache-2.0 | AOSP |
| musl(도우미와 `pw3-unpack`에 정적 링크) | 1.2.5 | MIT | https://musl.libc.org/releases/musl-1.2.5.tar.gz |
| zstd 압축 해제 라이브러리 | 1.5.6 | BSD-3-Clause 또는 GPL-2.0-only(이 프로젝트는 BSD-3-Clause로 사용) | https://github.com/facebook/zstd/releases/tag/v1.5.6 |
| SHA-256 구현 | Brad Conte | 퍼블릭 도메인 | https://github.com/B-Con/crypto-algorithms |
| Mozilla 루트 인증서 모음(curl 추출판) | 2026-09-25 | MPL-2.0 | https://curl.se/ca/cacert-2026-09-25.pem (파일 자체가 소스 형태) |
| 설치 화면의 글자 비트맵 | Noto Sans CJK SC와 Roboto로 렌더링 | 글꼴은 OFL-1.1과 Apache-2.0; 릴리스에는 렌더링 결과만 있고 글꼴 파일은 없음 | AOSP `external/noto-fonts`, `external/roboto-fonts` |

## 시스템 이미지의 GPL/LGPL 구성 요소

readom V40 시스템 이미지의 `/etc/NOTICE.html.gz`에서 읽었습니다(2026-10-15, 라이선스 블록 121개; Oasis 1 이미지도 같은 AOSP 제품 정의로 빌드). 릴리스는 이것들의 완전한 대응 소스를 함께 주거나 서면으로 제공해야 합니다.

| 파일 | 출처(AOSP 프로젝트) | 라이선스 | 이 기기에 필요한가 |
|---|---|---|---|
| `/kernel`, `/vendor/lib/modules/*.ko` | Lab126 커널 + `patches/android-core` | GPL-2.0-only | 필요 |
| `iptables`, `ip6tables` | `external/iptables` | GPL-2.0 | 필요(netd) |
| `ip`, `ss`, `tc` 등 | `external/iproute2` | GPL-2.0 | 필요 |
| `e2fsck`, `mke2fs`, `blkid`, `e2fsdroid` 등 | `external/e2fsprogs` | GPL-2.0(라이브러리는 LGPL/BSD) | 필요(ext4) |
| `libnl` | `external/libnl` | LGPL-2.1 | 필요 |
| `libselinux` | `external/selinux` | 라이브러리 자체는 퍼블릭 도메인; 프로젝트의 NOTICE에 다른 부분의 GPL 문구가 있어 GPL로 보고 소스를 함께 제공 | 필요 |
| `libexif` | `external/libexif` | LGPL-2.1 | 필요(갤러리, 이미지 메타데이터) |
| `libcap` | `external/libcap` | BSD 또는 GPL-2.0 | 필요 |
| `core-oj.jar`, `libopenjdk.so`, `libopenjdkjvm*.so` | `libcore`(ojluni), `art/openjdkjvm*` | GPL-2.0, Classpath 예외 포함 | 필요 |
| `dnsmasq` | `external/dnsmasq` | GPL-2.0 | 쓰지 않음: 핫스팟과 테더링용인데 이 기기는 핫스팟을 껐으므로(`config_wifi_softap_supported=false`) 실행되지 않음 |
| `fsck.f2fs`, `make_f2fs` | `external/f2fs-tools` | GPL-2.0 | 쓰지 않음: 이 기기는 ext4만 쓰므로 실행되지 않음 |
| `sgdisk` | `external/gptfdisk` | GPL-2.0 | 쓰지 않음: 외장 저장소 파티션용인데 이 기기에는 카드 슬롯이 없어 실행되지 않음 |
| `mmc_utils` | `external/mmc-utils` | GPL-2.0 | 디버깅 도구, `debug` 태그라 릴리스용 `user` 빌드에는 없음 |
| `gdbserver` | `prebuilts/misc`(소스는 GDB) | GPL | 디버깅 도구, `debug` 태그라 `user` 빌드에는 없음(I8) |
| `libfec_rs.a` | `external/fec` | LGPL-2.1 | 정적 라이브러리, NOTICE에 나옴 |
| WebView | 위와 같음 | LGPL-2.1 | 필요 |

**"쓰지 않음" 세 가지는 남겨 둡니다**(2026-10-15 평가):
- 얻는 것이 없습니다: 시스템 이미지는 고정 크기 파일(512 MiB)이고 부팅 때 통째로 읽으므로 이 400 KB 남짓을 빼도 읽는 시간이 줄지 않습니다. 실행되지 않으니 메모리도 프로세서도 쓰지 않고, 압축하면 패키지에서 0.2 MB 정도입니다.
- 드는 비용: AOSP의 일반 제품 정의(`base.mk`, `core_minimal.mk`)로 들어오는데, 8.1에는 기기 쪽에서 `PRODUCT_PACKAGES` 항목을 빼는 방법이 없어 `build/make`에 패치를 하고 동기화할 때마다 들고 다녀야 합니다.
- 소스 의무가 늘지 않습니다: 커널, `iptables`, `iproute2`, `e2fsprogs` 같은 필수 구성 요소는 어차피 릴리스와 함께 소스를 내야 하고, 패키징 스크립트가 NOTICE에 나온 것을 한꺼번에 처리합니다.
- 디버깅 도구(`gdbserver`, `mmc_utils`, 그리고 `su`, `strace`, `tcpdump`)는 모두 `debug` 태그라 `user` 빌드에서는 따로 손대지 않아도 이미지에 들어가지 않습니다.

## 소스 제공

- GitHub 릴리스마다 이미지 안 모든 copyleft 파일의 소스를 붙입니다. `tools/collect-copyleft-sources.py`가 이미지의 NOTICE를 파일 하나하나 추적해 만들고, 빌드에 쓰인 바로 그 소스인지 확인합니다:
  - AOSP 프로젝트 소스 꾸러미;
  - Amazon 커널 소스 원본;
  - `device/amazon/pw3/apps/sources.json`이 이 디렉터리의 모듈에 대해 밝힌 상류 소스;
  - `SOURCES.md`: 파일마다 대응하는 소스.
- 릴리스 태그 시점의 이 저장소 내용(패치, 설정, 빌드 스크립트, 핸드오프 모듈)이 그 소스의 나머지입니다.
- Chromium 소스 꾸러미는 6.7 GB로 GitHub의 파일당 한도를 넘으므로 서면 제안(최소 3년 유효)으로 대신하며, `SOURCES.md`에 적습니다.
- 빌드 도구 모음: AOSP `arm-linux-androideabi-4.9`(`0390252b`), musl 1.2.5, Ubuntu 22.04 빌드 가상 머신.
