---
name: rs485-spi-link
description: RS485 제품의 TI-nRF52 SPI1 링크 상세. 데이터 흐름, 부팅 순서, 런타임 설정 경로(spiA/spiM, FDS ID), SPI1 프로토콜과 응답 코드, MISO 결함. SPI 통신, 부팅 설정, BLE spiA 명령 관련 코드를 읽거나 고칠 때 먼저 읽는다.
---

# RS485 제품: TI-nRF52 SPI1 링크

새 SPI 명령을 추가하는 절차는 `spi-cmd-add` 스킬에 있다.

## 데이터 흐름

명령: App → BLE `spiA...` → nRF(FDS 저장) → SPI `spiM...` → `mmwdemo_spi1.c` → `mmw_cli.c`

측정 결과: BSS(RF) → DSS(`objectdetection.c`의 Range, Doppler, CFAR, AoA) → HSRAM → MSS → 로깅 UART TLV → nRF UART1(`uartOneD_parse_packet`) → 거리 선택과 보정 → BLE, RS485 Modbus. 현재 SPI1로는 측정 데이터를 보내지 않고 4바이트 응답 코드만 보낸다.

nRF의 BLE 파싱, SPI 송신, TI 패킷 처리는 모두 `main_thread_ti()` 메인 루프에서 실행되어 SPI 접근이 직렬화된다. `ti_boot_cfg_send()`가 끝나기 전에는 메인 루프가 시작되지 않으므로 BLE 명령도 처리되지 않는다(최대 6초).

## 부팅 순서 (`mss_main.c`의 `MmwDemo_initTask`)

1. CLI를 초기화한다. 이 단계에서는 auto-config를 실행하지 않는다.
2. SPI1을 초기화하고, `initTask` 우선순위를 SPI1 태스크보다 높인 뒤 SPI1 태스크를 생성한다.
3. `MmwDemo_spi1WaitBootCfg()`로 nRF의 부팅 설정을 최대 5초 기다린다. `spiMaa`와 `spiMba`를 모두 받으면 대기가 끝나고, 시간이 초과되면 테이블 기본값을 사용한다.
4. `MmwDemo_CLIRunAutoConfig()`가 `sensorStart`까지 실행한다.

nRF 쪽(`main()`의 `ti_boot_cfg_send()`)은 다음 순서로 보낸다. 각 명령은 코드 3을 받을 때까지 100ms 간격으로 재시도하며, 전체 제한 시간은 명령별이 아니라 합계 6초다.

1. FDS에 값이 있는 `spiMd`~`spiMi`만 보낸다. 값이 없으면 TI 기본값을 유지한다.
2. `spiMaa####`를 보낸다. FDS에 값이 없으면 기본값 1000을 보낸다.
3. `spiMba#`을 보낸다. FDS에 값이 없으면 기본값 0을 보낸다. TI auto-config를 시작시키는 명령이므로 항상 마지막에 둔다.

**`spiMca`(MBF)는 이 순서에 없다.** nRF가 TI 패킷을 처음 받을 때, 또는 3초 이상 끊겼다가 다시 받을 때 `ti_mbf_sync_process()`가 FDS 값을 보낸다. 따라서 MBF 저장값은 센서 시작 후에 적용된다.

## 런타임 설정 경로

자동 설정 테이블의 일부 항목은 변경 가능한 RAM 버퍼(`gMmwDemo*Cmd`)를 가리키며, 재부팅하면 기본값으로 돌아간다.

| 종류 | BLE → SPI | TI CLI 명령 | FDS ID | BLE 수신 시 nRF 동작 | TI 적용 시점 |
|---|---|---|---|---|---|
| 부팅 전용 | `spiAa` → `spiMaa` | `frameCfg` | 33 | FDS 저장만 | 다음 전원 인가 후 첫 `sensorStart` |
| 부팅 전용 | `spiAb` → `spiMba` | `lowPower` | 34 | FDS 저장만 | 다음 전원 인가 후 첫 `sensorStart` |
| 동적 | `spiAc` → `spiMca` | `multiObjBeamForming` | 31, 32 | FDS 저장 후 SPI 송신 | 다음 프레임 |
| 동적 | `spiAd`~`spiAf` → `spiMd`~`spiMf` | `clutterRemoval`, `calibDcRangeSig`, `extendedMaxVelocity` | 35~37 | FDS 저장 후 SPI 송신 | 다음 프레임 |
| 동적 | `spiAg` → `spiMg` | `aoaFovCfg` | 38 | FDS 저장 후 SPI 송신 | 다음 프레임 |
| 동적 | `spiAh`, `spiAi` → `spiMh`, `spiMi` | `cfarFovCfg` (거리, 속도) | 39, 40 | FDS 저장 후 SPI 송신 | 다음 프레임 |

- `spiA?L`은 FDS 값을 읽어 BLE로 응답한다. `spiAa`, `spiAb`, `spiAd`~`spiAi`는 FDS에 값이 없으면 기본값으로 응답한다.
- 쓰기 명령은 BLE 응답이 없다(사양서와 일치). SPI 전송이 실패해도 nRF 로그만 남고 재시도하지 않으므로, App은 실패를 알 수 없다. 저장된 값은 다음 부팅 때 복원된다.
- auto-config 시작 후 받은 `spiMaa`, `spiMba`도 코드 3으로 응답하고 값은 무시한다(TI 내부 상태 1). 코드 3이 곧 적용 완료를 뜻하지는 않는다.
- FDS ID 38~40은 압축 형식으로 저장한다. 형식은 `cho_fds.h`의 주석을 따른다. MBF 임계값(ID 32)은 float 비트 값으로 저장한다.

## SPI1 프로토콜 (`mmwdemo_spi1.c`)

- 물리 설정: 125kHz(보드 DTS의 `spi-max-frequency`), SPI 모드 0, MSB 우선, 8비트. CS는 nRF P0.02다. CPHA1은 시험 결과 더 나빠져 되돌렸다.
- 명령은 고정 길이 ASCII이고, CS 한 번에 1바이트씩 전송한다. 최대 길이는 `MMWDEMO_SPI1_CMD_MAX_LEN`과 nRF `SPI_CMD_MAX_LEN`(둘 다 17)이다. DMA를 쓰지 않는 경로에서는 CS당 2바이트를 받지 못하므로 `MMWDEMO_SPI1_CHUNK_LEN`은 1로 유지한다.
- `spiM...` 명령은 하나의 매처가 `gMmwDemoSpi1CmdPatterns[]`를 사용해 처리한다. 5번째 바이트로 패턴을 고르므로 이 바이트는 명령마다 달라야 한다. `#`은 숫자 자리다. 현재 `a`~`i`를 사용 중이다.
- nRF는 명령 전송 후 50ms 바쁜 대기(`SPI_CHUNK_GAP_US`)를 하고 4바이트 응답을 읽는다. TI 핸들러는 이 시간 안에 값 처리를 끝내고 응답 전송에 들어가야 한다. 이 대기 중 쌓이는 TI 패킷 때문에 nRF의 UART1 링 버퍼는 4096바이트로 잡혀 있다.
- 응답은 4바이트 온도계 코드다. 코드 N은 앞쪽 `0xFF` N개와 나머지 `0x00`으로 보내고, 수신 측은 앞쪽의 정확한 `0xFF` 개수를 센다. 현재 코드 3(`FF FF FF 00`)은 수락, 코드 0(`00 00 00 00`)은 거부이며 다른 코드는 쓰지 않는다.

## 사양서와 코드의 차이

사양서를 읽을 때 주의할 점과 사양서-코드 차이 표는 `spi-cmd-add` 스킬에 있다. 사양서를 다룰 때는 그 스킬을 먼저 읽는다.

아직 고치지 않은 `spiAca` 처리 문제가 있다. 사용자에게 이미 알린 내용이다.

- 9.99 초과 값 검사 전에 FDS에 먼저 저장한다.
- BLE 경로는 임계값을 소수 셋째 자리에서 버리고, `ti_mbf_sync_process()`는 반올림한다. 예를 들어 `0.555`는 즉시 전송 때 `0.55`, 재동기화 때 `0.56`이 될 수 있다.

## 제약 상세

- **MISO 하강 전이 결함:** MISO가 1에서 0으로 바뀌는 비트가 패턴에 따라 재현성 있게 1로 읽힌다(반대 방향 오류는 관측되지 않음). 원인은 하드웨어로 추정되지만 수정되지 않았으므로, 임의 데이터를 MISO로 보내지 않고 온도계 코드로 우회한다. 원시 값 `FF FF FF 80`은 코드 3으로 정상 해석된다. 숫자 응답이 필요하면 새 인코딩을 설계해야 한다.
- **SPI1 태스크는 유휴 상태에서도 양보하지 않는다:** `dmaEnable=0`이면 SDK 전송 함수가 마스터 클럭을 바쁜 대기하므로, 우선순위 2 이하의 태스크가 실행되지 못한다. SPI1 태스크 생성 후에도 실행되어야 하는 코드는 우선순위를 더 높게 둔다.
- **SPI 수신 경로에서 `CLI_write`를 호출하지 않는다:** 폴링 방식 UART 송신이라 느려서, 처리 중에 들어오는 명령 바이트를 놓친다. 응답을 먼저 보내고 로그는 그 뒤에 남긴다. 예외는 매처의 resync 경고뿐이다. 응답 후 로그를 쓰는 동안에도 다음 명령을 놓칠 수 있는데, 코드상 부팅 명령은 재시도로 복구되지만 런타임 명령은 재시도가 없다(코드 분석 결과이며 하드웨어로 확인한 내용은 아니다).
- **nRF 주석 일부는 옛 분석이다:** `cho_test_code_260807.c`의 `SPI_CS_SETUP_DELAY_US` 설명(첫 클럭 비트 손상)과 `SPI_CHUNK_GAP_US` 설명(2바이트 청크)은 원인 규명 전의 내용이다. 200us 지연은 시험에서 결함에 영향이 없었지만 코드에는 남아 있다.
