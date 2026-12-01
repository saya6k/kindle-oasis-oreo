# kindle-oasis-oreo

Kindle Oasis 1(8세대, 2016, 펌웨어 5.16.2.1.1)에서 Android 8.1(Oreo)을 돌리는 포팅입니다. [hbyxabc/readom](https://github.com/hbyxabc/readom)(Kindle Paperwhite 3용 Android 8.1) `1ff87b9`를 바탕으로 했습니다.

An Android 8.1 (Oreo) port for the Kindle Oasis 1 (8th generation, 2016, firmware 5.16.2.1.1), built on [hbyxabc/readom](https://github.com/hbyxabc/readom) `1ff87b9` (Android 8.1 for the Kindle Paperwhite 3). English summary below.

> Amazon, RIDI와 관계없는 개인 프로젝트입니다. 쓰는 책임은 각자에게 있습니다.

## readom과 같은 점

- 파티션이나 부트로더를 건드리지 않습니다. 시스템은 킨들 사용자 영역(FAT)의 이미지 파일 두 개이고, 순정 커널에서 넘겨받아 부팅합니다. 전원 버튼을 길게 누르면 순정 킨들로 돌아갑니다.
- 기기마다 다른 데이터(웨이브폼, Wi-Fi 펌웨어·보정값, MAC, 일련번호)는 저장소에 없고, 설치할 때 각자의 기기에서 가져옵니다.
- 설계 기록과 빌드 방법은 readom의 문서를 그대로 따릅니다: [README.en.md](../README.en.md) · [README.zh.md](../README.zh.md) · [CONTRIBUTING.en.md](../CONTRIBUTING.en.md) · [docs/](../docs/).

## Oasis 1에서 된 것

모두 실기기에서 확인했습니다. 패치별 확인 기록은 [patches/VERIFICATION.md](../patches/VERIFICATION.md)에 있습니다.

| 항목 | 내용 |
|---|---|
| 부팅 | 핸드오프 프로필 3(`boot/profiles/duet-5.16.2.1.1.json`, 2G/2G 분할, RAM 두 뱅크), duet 커널(`config/models/duet.config`, Falcon 끔) |
| 화면·터치 | EPDC 1072×1448 회전 0(UR), cyttsp4 터치 |
| Wi-Fi | BCM4343W를 backports-4.4.2 brcmfmac으로(`patches/backports-4.4.2/`). 순정 `dhd.ko`는 구조체 배치가 달라 쓸 수 없음 |
| 페이지 키 | GPIO5_14/GPIO5_11을 gpio-keys로(`patches/android-core/1058`) |
| 회전 | BMA2x2 가속도계(I2C 세 번째 버스 0x18, Bosch GPL 드라이버, `1061`), 센서 HAL(`device/amazon/pw3/sensors/`), 배치 P7 실측. 0°/180° 그립 전환(`frameworks/base 0084, 0096`) |
| 배터리 | 커버 배터리 합산 잔량과 커버만 붙었을 때의 충전 표시(`1060`, `health/`) |
| 전원 끄기 | MAX77696가 꺼졌다 바로 켜지던 문제: RTC·워치독·수동 리셋 깨우기를 지우고 종료(`1063`–`1065`). 끈 뒤 전원 키를 약 10초 누르면 켜짐 |
| 화면 | 앱 전환 시 전체 새로고침, E Ink용 앱 선택 대화상자, 잠들기 전 프론트라이트 유지, 꺼질 때 킨들 순정 종료 그림(`0092`–`0095`) |
| 한국어 | 기본 언어 한국어·Asia/Seoul, 한국어 두벌식 키보드(`apps/RidiKeyboard`, RIDI PAPER PRO의 Apache-2.0 코드) |
| 설정 | 킨들 설정과 같은 구조의 설정 화면(`patches/aosp-settings/0010`–`0015`). 아이콘과 Amazon Ember 글꼴은 저장소에 없고 실행할 때 각자의 킨들에서 복사(`kindle-assets`) |
| 브라우저 | 주소창만 있는 가벼운 Browser2(RIDI PAPER PRO, Apache-2.0) |
| 배포용 빌드 | `user` 빌드(su 없음, adb 기본 꺼짐, 자체 키). 교보 eBook, 교보도서관, 알라딘 eBook, YES24(USB 디버깅을 끄면) 동작 확인 |

## 이 저장소에 없는 것

- **RIDI 바이너리**: RIDI의 그림은 패치에서도 뺐습니다(최종 결과는 같음). 선택 사항이 두 가지 있습니다.
  - **리디바탕 글꼴**(OFL-1.1): [fonts/RIDIBATANG.md](../device/amazon/pw3/fonts/RIDIBATANG.md)대로 넣으면 한글을 리디바탕으로 그립니다. 없으면 Noto Sans CJK.
  - **Chromium 138 WebView**: [apps/SystemWebViewM138/PW3-SOURCE.md](../device/amazon/pw3/apps/SystemWebViewM138/PW3-SOURCE.md)대로 직접 빌드해 넣으면 씁니다. 없으면 AOSP 128.
- **서명 키**: 배포용 빌드는 `tools/make-release-keys.sh`로 각자 만든 키로 서명합니다.

## 빌드

readom의 빌드 VM(또는 같은 경로·호스트명을 재현한 x86-64 Linux 컨테이너)에서:

```bash
bash /mnt/port/tools/build-duet.sh koa1-dev38          # 시험용 userdebug
bash /mnt/port/tools/build-duet.sh koa1-dev38 user     # 배포용 user (/release-keys의 키)
```

결과는 `/mnt/build-share/entry-<버전>/launcher/Readom.sh`와 `payload-<버전>/readom-system-<버전>.img.zst`입니다.

## 설치

1. 탈옥한 Oasis 1의 `documents/`에 `Readom.sh`와 `readom-system-*.img.zst`를 넣습니다.
2. **USB를 뺀 채로** 서재에서 Readom을 엽니다(꽂혀 있으면 E104).
3. 데이터 이미지 크기가 바뀌는 빌드(1.75 GiB)로 처음 바꿀 때는 `android/data.img`를 지우고 설치합니다.

## 알아 둘 점

- 서명 키가 다른 빌드로 바꾸는 첫 설치에서는 시스템 설정이 초기화되고, **설치한 앱의 권한이 사라집니다**. 각 앱을 자기 APK로 덮어 설치(`adb install -r`)하면 데이터를 지킨 채 돌아옵니다([docs/known-issues.en.md](../docs/known-issues.en.md) 11).
- 한국 전자책 앱 몇 개는 USB 디버깅이나 `su`가 있으면 실행되지 않습니다. 배포용 빌드에서 디버깅을 끄고 쓰세요.

## English summary

Android 8.1 on the Kindle Oasis 1, from readom's source build, with no partition written. Verified on a device: boot through handover profile 3, display and touch, Wi-Fi through backports brcmfmac, page keys, the BMA2x2 accelerometer with 0°/180° grip turning, the cover battery, a power-off that stays off (MAX77696 wakes cleared), and a `user` release build. The image defaults to Korean and has Kindle-style settings whose icons and Amazon Ember font are copied from the owner's own Kindle at run time. RIDI's artwork is not in this repository; RIDI Batang (OFL) and the Chromium 138 WebView are optional and built in only when you supply them. Build with `tools/build-duet.sh` in readom's build VM.

## 라이선스 / Licence

readom과 같습니다: Apache-2.0, 커널 패치는 GPL-2.0. 파일별 표기는 [REUSE.toml](../REUSE.toml)과 [LICENSES/](../LICENSES/)에 있습니다.

## 고마운 곳 / Credits

- [hbyxabc/readom](https://github.com/hbyxabc/readom): 이 포팅의 바탕
- [INO-33](https://github.com/INO-33)의 RIDI PAPER PRO Android 포팅: 키보드, 브라우저, 설정 화면, E Ink 조정, WebView 빌드 방법
