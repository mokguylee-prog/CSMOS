# CSMOS 실하드웨어 부팅

CSMOS는 GRUB을 사용하지 않는다.

두 부팅 경로가 있다.

- 커스텀 BIOS 이미지: `make bios-img`
- optional Limine BIOS/UEFI ISO: `make iso`

커스텀 경로가 프로젝트 자체 부트로더다. Limine은 자체 부트로더가
성숙해지는 동안 병행 호환 경로로 유지한다.

## ISO 빌드

```sh
make install-deps
make build
make iso
```

`csmos.iso`가 생성된다.

## QEMU 테스트

```sh
make run-iso
make run-uefi
```

## USB 기록

macOS:

```sh
diskutil list
make usb DEVICE=/dev/diskX
```

Linux:

```sh
lsblk -d -o NAME,SIZE,MODEL
make usb DEVICE=/dev/sdX
```

커스텀 BIOS 이미지:

```sh
make usb-bios DEVICE=/dev/diskX
```

USB 타깃은 기록 전에 `yes`를 묻고, 선택한 디바이스 전체를 지운다.

## 노트북 펌웨어

- Secure Boot를 비활성화한다.
- UEFI를 먼저 시도하고, 가능하면 legacy/CSM 모드를 시도한다.
- 화면이 계속 비어 있으면, 노트북이나 독이 COM1 시리얼을 노출할 경우
  그것을 사용한다.
- 커널이 VGA text 출력을 함께 내보내지만, 순수 UEFI 그래픽 전용 장비는
  나중에 framebuffer 드라이버가 필요할 수 있다.

## 현재 한계

이것은 부팅 가능한 OS 이미지 경로이지, 내부 디스크용 완전한 설치기가
아니다. 스토리지 드라이버, 파티셔닝, 파일시스템, 설치 워크플로는 아직
향후 작업이다.
