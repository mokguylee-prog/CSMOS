# CSMOS 에이전트 지침

이 저장소에서 작업을 시작할 때 이 파일을 먼저 읽고, 이어서 다음을 읽는다.

1. `docs/PROJECT_MEMORY.md`
2. `CSMOS.md`
3. `docs/PORTING.md`

중요한 프로젝트 방향:

- CSMOS는 자체 부트로더를 가져야 한다.
- active 부팅 경로에는 GRUB을 사용하지 않는다.
- Limine은 optional 호환/디버그 경로로 남길 수 있다.
- 루트 `README.md`는 CSMOS를 설명하는 상태로 유지한다.
- 가져온 SMOS 문서가 이 저장소에 있다고 가정하지 않는다.
- 별도 요청이 없는 한 사용자가 작성했거나 가져온 문서를 보존한다.

부트로더, 이미지, USB 동작을 바꾸기 전에 `docs/PROJECT_MEMORY.md`를
검토하고, 결정이 바뀌면 갱신한다.
