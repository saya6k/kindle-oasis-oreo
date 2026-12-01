<!-- 한국어나 영어로 쓰면 됩니다 / Korean or English is fine -->

## 바꾼 것 / What changed



## 이유 / Why

<!-- 근거: 실측, 로그, 사양, 상류의 방식. 추론과 실측은 나눠 씁니다. -->
<!-- The evidence: measurements, logs, specifications, what upstream does. Keep inference and measurement apart. -->



## 어디까지 확인했나 / How far it was verified

- [ ] Linux에서 `python3 tools/run-tests.py` 통과 / passes on Linux
- [ ] 빌드 VM에서만 도는 부분을 고쳤다면 거기서 전체를 돌림 / where it touches what only runs in the build VM, the full suite ran there
- [ ] Oasis 1에서 확인(빌드 번호와 본 것) / checked on an Oasis 1 (build number, what you saw)

## 확인 목록 / Checklist

- [ ] 한쪽 언어의 문서를 고쳤다면 다른 쪽도 고침 / a document changed in one language is changed in the other
- [ ] 패치를 고쳤다면 `patches/VERIFICATION.md`도 맞춤 / a changed patch is reflected in `patches/VERIFICATION.md`
- [ ] framework 리소스는 값만 바꾸고 새 이름을 더하지 않음 / framework resources: values changed, no new names
- [ ] 기기별 데이터 없음: 일련번호, MAC, Wi‑Fi 이름, 웨이브폼, 보정값 / no device-specific data: serial numbers, MACs, Wi-Fi names, waveforms, calibration
