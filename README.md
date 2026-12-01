# kindle-oasis-oreo

English: [README.en.md](README.en.md)

Kindle Oasis 1(8세대, 2016, 펌웨어 5.16.2.1.1)에서 Android 8.1(Oreo)을 돌리는 포팅입니다. [hbyxabc/readom](https://github.com/hbyxabc/readom)(다른 Kindle 모델용 Android 8.1) `1ff87b9`를 바탕으로 했고, 이 저장소는 Oasis 1만 지원합니다.

> Amazon, RIDI와 관계없는 개인 프로젝트입니다. 쓰는 책임은 각자에게 있습니다.

## readom과 같은 점

- 파티션이나 부트로더를 건드리지 않습니다. 시스템은 킨들 사용자 영역(FAT)의 이미지 파일 두 개이고, 순정 커널에서 넘겨받아 부팅합니다. 전원 버튼을 길게 누르면 순정 킨들로 돌아갑니다.
- 기기마다 다른 데이터(웨이브폼, Wi-Fi 펌웨어·보정값, MAC, 일련번호)는 저장소에 없고, 설치할 때 각자의 기기에서 가져옵니다.
- 설계 기록과 측정값은 readom이 원래 기기에서 잰 것이라 이 저장소에 두지 않았습니다. 원문은 [readom `1ff87b9`의 docs/](https://github.com/hbyxabc/readom/tree/1ff87b9/docs)에 있고, 코드 주석과 패치 설명에서 `readom:docs/…`라고 쓴 것은 그 문서를 가리킵니다.

## Oasis 1에서 된 것

모두 실기기에서 확인했습니다. 패치별 확인 기록은 [patches/VERIFICATION.md](patches/VERIFICATION.md)에 있습니다.

| 항목 | 내용 |
|---|---|
| 부팅 | 핸드오프 프로필 3(`boot/profiles/duet-5.16.2.1.1.json`, 2G/2G 분할, RAM 두 뱅크), duet 커널(`config/models/duet.config`, Falcon 끔) |
| 화면·터치 | EPDC 1072×1448 회전 0(UR), cyttsp4 터치 |
| Wi-Fi | BCM4343W를 backports-4.4.2 brcmfmac으로(`patches/backports-4.4.2/`). 순정 `dhd.ko`는 구조체 배치가 달라 쓸 수 없음 |
| 페이지 키 | GPIO5_14/GPIO5_11을 gpio-keys로(`patches/android-core/1058`) |
| 회전 | BMA2x2 가속도계(I2C 세 번째 버스 0x18, Bosch GPL 드라이버, `1061`), 센서 HAL(`device/amazon/duet/sensors/`), 배치 P7 실측. 0°/180° 그립 전환(`frameworks/base 0084, 0096`) |
| 배터리 | 커버 배터리 합산 잔량과 커버만 붙었을 때의 충전 표시(`1060`, `health/`) |
| 전원 끄기 | MAX77696가 꺼졌다 바로 켜지던 문제: RTC·워치독·수동 리셋 깨우기를 지우고 종료(`1063`–`1065`). 끈 뒤 전원 키를 약 10초 누르면 켜짐 |
| 화면 | 앱 전환 시 전체 새로고침, E Ink용 앱 선택 대화상자, 잠들기 전 프론트라이트 유지, 꺼질 때 킨들 순정 종료 그림(`0092`–`0095`) |
| 한국어 | 기본 언어 한국어·Asia/Seoul, 한국어 두벌식 키보드(`apps/RidiKeyboard`, RIDI PAPER PRO의 Apache-2.0 코드) |
| 설정 | 킨들 설정과 같은 구조의 설정 화면(`patches/aosp-settings/0010`–`0015`). 아이콘과 Amazon Ember 글꼴은 저장소에 없고 실행할 때 각자의 킨들에서 복사(`kindle-assets`) |
| 브라우저 | 주소창만 있는 가벼운 Browser2(RIDI PAPER PRO, Apache-2.0) |
| 배포용 빌드 | `user` 빌드(su 없음, adb 기본 꺼짐, 자체 키). 교보 eBook, 교보도서관, 알라딘 eBook, YES24(USB 디버깅을 끄면) 동작 확인 |
| 앱 컴파일 | `dalvik.vm.dex2oat-Xmx=192m`(`duet.mk`)으로 dex2oat가 돕니다. AOSP 기본값 512m에서는 2G/2G 커널에서 힙을 잡지 못해 모든 앱이 JIT로만 돌았습니다(koa1-dev41) |

## 이 저장소에 없는 것

- **RIDI 바이너리**: RIDI의 그림은 패치에서도 뺐습니다(최종 결과는 같음). 선택 사항이 두 가지 있습니다.
  - **리디바탕 글꼴**(OFL-1.1): [fonts/RIDIBATANG.md](device/amazon/duet/fonts/RIDIBATANG.md)대로 넣으면 한글을 리디바탕으로 그립니다. 없으면 Noto Sans CJK.
  - **Chromium 138 WebView**: [apps/SystemWebViewM138/SOURCE.md](device/amazon/duet/apps/SystemWebViewM138/SOURCE.md)대로 직접 빌드해 넣으면 씁니다. 없으면 AOSP 128.
- **서명 키**: 배포용 빌드는 `tools/make-release-keys.sh`로 각자 만든 키로 서명합니다.

## 빌드

readom의 빌드 VM(또는 같은 경로·호스트명을 재현한 x86-64 Linux 컨테이너)에서:

```bash
bash /mnt/port/tools/build-duet.sh koa1-dev42          # 시험용 userdebug
bash /mnt/port/tools/build-duet.sh koa1-dev42 user     # 배포용 user (/release-keys의 키)
```

결과는 `/mnt/build-share/entry-<버전>/launcher/Readom.sh`와 `payload-<버전>/readom-system-<버전>.img.zst`입니다. 빌드 환경을 처음부터 꾸리는 방법은 [docs/build-environment.md](docs/build-environment.md)에, 테스트와 패치를 고치는 방법은 `CONTRIBUTING.md`에 있습니다.

## 설치

1. 탈옥한 Oasis 1의 `documents/`에 `Readom.sh`와 `readom-system-*.img.zst`를 넣습니다.
2. **USB를 뺀 채로** 서재에서 Readom을 엽니다(꽂혀 있으면 E104).
3. 데이터 이미지 크기가 바뀌는 빌드(1.75 GiB)로 처음 바꿀 때는 `android/data.img`를 지우고 설치합니다.

### 오류 코드

설치 화면이 멈추며 보여 주는 코드입니다.

| 코드 | 뜻 | 할 일 |
|---|---|---|
| E101 | 기종이나 펌웨어 버전이 맞지 않음 | 아무 파일도 바뀌지 않았습니다. 펌웨어가 더 오래됐다면 5.16.2.1.1로 올린 뒤 다시 누릅니다. 서재에서 Readom이 사라졌으면 탈옥을 한 번 더 합니다 |
| E102 | 배터리가 40% 미만이고 충전 중이 아님 | 충전한 뒤 다시 누릅니다 |
| E103 | 이전 설치가 아직 진행 중 | 끝날 때까지 기다립니다 |
| E104 | 킨들이 컴퓨터에 연결되어 있음 | 컴퓨터에서 킨들 드라이브를 꺼내고 케이블을 뺀 뒤 다시 누릅니다. 충전기는 괜찮습니다 |
| E201 | 다운로드가 끊김 | Wi-Fi를 확인하고 다시 누르면 이어서 받습니다. `readom-system-*.img.zst`를 `documents/`에 직접 넣어도 됩니다 |
| E202 | 받아야 하는데 Wi-Fi가 연결되어 있지 않음 | Wi-Fi를 연결하거나 `readom-system-*.img.zst`를 `documents/`에 넣고 다시 누릅니다 |
| E203 | 다운로드가 안전한지 확인할 수 없음 | 킨들의 날짜와 시간부터 확인합니다. 시간이 맞는데도 다시 나오면 문제를 알려 주세요 |
| E302 | 패키지가 불완전하거나 손상되어 지웠음 | 다시 누르거나 파일을 다시 복사합니다 |
| E303 | 이 릴리스 자체의 문제 | 이전 버전을 쓰고, `android/logs` 폴더와 함께 문제를 알려 주세요 |
| E304 | 킨들에 있는 Android 데이터가 호환되지 않는 버전 | 이전 버전을 계속 씁니다. Android를 설치한 적이 없다면 컴퓨터에서 `android/data.img`를 지우고 다시 누릅니다 |
| E401 | 공간이 부족함 | 화면에 나온 만큼 책을 지우고 다시 누릅니다 |
| E402 | 저장소 읽기·쓰기 실패 | 킨들을 다시 시작하고 다시 누릅니다 |
| E403 | 메모리 부족 | 킨들을 다시 시작하고 다시 누릅니다 |
| E404 | 킨들 드라이브의 파일 시스템이 어긋남(쓸 자리가 다른 파일과 겹침) | 그 자리에는 아무것도 쓰지 않았습니다. 킨들을 컴퓨터에 연결해 드라이브를 검사·복구한 뒤 다시 누릅니다 |

## 알아 둘 점

- 서명 키가 다른 빌드로 바꾸는 첫 설치에서는 시스템 설정이 초기화되고, **설치한 앱의 권한이 사라집니다**. 각 앱을 자기 APK로 덮어 설치(`adb install -r`, 분할 APK는 `adb install-multiple -r`)하면 데이터와 로그인을 지킨 채 돌아옵니다. 런타임 권한은 다시 묻습니다. 같은 키로 서명한 빌드끼리 올릴 때는 생기지 않습니다.
- 한국 전자책 앱 몇 개는 USB 디버깅이나 `su`가 있으면 실행되지 않습니다. 배포용 빌드에서 디버깅을 끄고 쓰세요.
- 업그레이드 뒤 첫 부팅은 설치된 앱을 컴파일합니다(앱마다 최대 1–2분, CPU 하나 사용). 같은 이유로 새 앱 설치도 더 걸립니다.
- adb 시리얼은 제품을 따라가서, 플랫폼 이름을 duet으로 바꾼 koa1-dev40에서 바뀌었습니다. 예전 시리얼을 허용했던 컴퓨터는 다시 묻습니다.
- 화면을 뒤집으면 페이지 키도 바뀝니다(frameworks/native 0010, koa1-dev42부터). RIDIPAPER 4는 스스로도 키를 바꾸므로, 뒤집은 뒤 키가 반대로 움직이면 RIDIPAPER 4의 페이지 키 설정을 바꾸세요.
- 기본 홈 화면이 바뀐 빌드로 올리면 이미 있는 홈 화면에는 빠진 기본 항목만 더해지고, 옮기거나 더한 것은 그대로 둡니다. 직접 지운 기본 아이콘은 그 빌드에서 한 번 다시 생깁니다.

## 라이선스

readom과 같습니다: Apache-2.0, 커널 패치와 `boot/`는 GPL-2.0. 파일별 표기는 [REUSE.toml](REUSE.toml)과 [LICENSES/](LICENSES/)에, 이미지에 들어가는 서드파티 구성 요소는 `THIRD_PARTY.md`에 있습니다.

## 고마운 곳

- [hbyxabc/readom](https://github.com/hbyxabc/readom): 이 포팅의 바탕
- [INO-33](https://github.com/INO-33)의 RIDI PAPER PRO Android 포팅: 키보드, 브라우저, 설정 화면, E Ink 조정, WebView 빌드 방법
