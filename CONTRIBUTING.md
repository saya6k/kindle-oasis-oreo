# 기여하기

English: [CONTRIBUTING.en.md](CONTRIBUTING.en.md)

이 저장소는 Kindle Oasis 1(duet)만 다룹니다. 이슈와 풀 리퀘스트는 한국어나 영어로 쓰면 됩니다.

## 빌드 환경

- 빌드는 readom의 빌드 VM에서 합니다: x86-64 Ubuntu 22.04, 호스트명 `lima-duet`, 사용자 `builder`, 이 저장소가 `/mnt/port`, 결과가 `/mnt/build-share`, AOSP 트리가 `/home/builder/android-src`. VM은 `tools/vm.sh`로 만듭니다. 컨테이너로 처음부터 꾸리는 전체 절차(입력 파일, AOSP, chroot, 서명 키, 순정 커널 트리)는 [docs/build-environment.md](docs/build-environment.md)에 있습니다.
- 같은 경로와 호스트명을 재현한 x86-64 Linux 컨테이너에서도 됩니다. 빌드 스크립트가 호스트명과 사용자를 확인합니다.
- 전체 빌드는 `tools/build-duet.sh VERSION [user]` 하나입니다: duet 커널, AOSP 시스템, 내보내기, 설치 패키지, 설치 화면, `Readom.sh`까지 만듭니다.

## 테스트

- 바꾼 뒤에는 Linux에서 `python3 tools/run-tests.py`를 돌립니다. macOS에서는 C 테스트의 ASan이 맞지 않으니 Linux 컨테이너(`python:3.12` 등)를 쓰세요.
- CI(`.github/workflows/tests.yml`)는 푸시와 풀 리퀘스트마다 `python3 tools/run-tests.py --cc gcc --cxx g++ --zstd-archive …`과 `reuse lint`를 돌립니다.
- 빌드 VM, 만든 이미지, 기기가 있어야 하는 테스트는 건너뛰고, 무엇이 필요한지 목록으로 알려 줍니다.
- 새 테스트 파일은 `tools/run-tests.py`에 등록해야 합니다(`every-test-runs`가 확인).
- 문서는 한국어와 영어 쌍(`README.md`, `CONTRIBUTING.md`, `THIRD_PARTY.md`)이고, 한쪽을 고치면 다른 쪽도 고칩니다(`doc-pairs`가 구조를 비교).

## 개인 데이터

- 기기마다 다른 값(일련번호, MAC, Wi-Fi 이름, 웨이브폼, 보정값)과 Amazon의 파일, 서명 키는 저장소에 넣지 않습니다. 설치할 때 각자의 기기에서 가져오거나 실행할 때 만듭니다.
- 풀 리퀘스트에 넣을 수 있는 바이너리는 이미지뿐입니다. CI가 `tools/check-pr-scope.py`로 확인합니다.
- `tools/check-private-data.py`가 공개될 파일을 검사합니다(테스트에 포함). 커밋 전에 돌게 하려면 `git config core.hooksPath tools/git-hooks`.

## 패치

- `patches/<프로젝트>/NNNN-*.patch`는 고정된 AOSP·커널 트리에 대한 diff이고, 빌드가 `tools/apply-patch-series.py`로 순서대로 적용합니다. 이미 적용된 패치를 고치면 그 프로젝트는 새 소스 트리에서 다시 시작해야 합니다.
- 패치 본문 위에는 **왜** 바꾸는지와 그 근거를 글로 씁니다.
- `frameworks/base` 리소스를 오버레이할 때는 값만 바꾸고 새 이름을 더하지 않습니다. 새 이름은 `R.java`를 바꾸고, 그러면 부트 이미지가 바뀌어 `/data`의 앱을 모두 다시 컴파일하게 됩니다.
- 패치 설명에 기기에서 아직 돌려 보지 않았다고 쓴 패치는 `patches/VERIFICATION.md`에 한 줄씩 있고, 기기에서 확인하면 그 줄을 고칩니다(`patch-verification`이 둘을 맞춰 봄).
