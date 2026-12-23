# CLAUDE.md

## 프로젝트 개요

TI Out-of-Box 데모를 기반으로 한 IWR1843AOP 레이더 펌웨어이며, 수위계 제품에 쓰인다. TI 칩은 SPI1 슬레이브로 nRF52(BLE 게이트웨이)에 연결된다. 파일별 역할은 `code_description.txt`에 설명되어 있다.

## 제품별 프로젝트 (RS485 / Analog)

출력 방식에 따라 프로젝트가 나뉜다. 사용자가 어느 제품을 말하는지 확인하고 **해당 제품의 폴더만** 수정한다. 사용자도 그 폴더 단위로 빌드한다.

| 제품 | TI (`C:\Users\sandr\workspace_ccstheia\`) | nRF52 (`C:\ncs\v2.6.0\samples\SUINTECH_WaterLevelMeter\samples\`) | nRF 보드 | nRF-TI SPI |
|---|---|---|---|---|
| 기존 RS485 출력 | `out_of_box_1843_dss`, `Out_Of_Box_1843_MSS` | `5_80GD_TI_V1` | `ti_iwr1843_nrf52_v1` | 있음 |
| 신규 Analog 출력 | `out_of_box_1843_dss_analog`, `Out_Of_Box_1843_MSS_ANALOG` | `6_80GA_TI_V1` | `ti_iwr1843_nrf52_v1_analog` | 없음 |

- Analog TI 프로젝트는 26.12.14에 RS485 프로젝트를 복제해 만들었다. 복제 직후 `aop` 이미지는 RS485 쪽과 바이트 단위로 같았다. 이후 두 쪽은 따로 수정되므로, 한쪽만 고친 내용을 다른 쪽에 옮길지는 사용자에게 묻는다.
- Analog MSS는 `out_of_box_1843_dss_analog`를 참조하고, 최종 이미지는 `Out_Of_Box_1843_MSS_ANALOG/aop/out_of_box_1843_analog_aop.bin`이다. 빌드 구성은 `aop`만 쓴다(`aop_factory`는 26.12.17 삭제).
- **현재 Analog TI는 부팅 후 레이더로 잰 거리(raw mm 텍스트)를 Data UART로 1회만 보낸다(26.12.21).** `mss_main.c`의 `MMWDEMO_ANALOG_ONE_SHOT_DIST`를 0으로 하면 레이더 없는 `"1234"`/`"5678"` 시험으로 돌아간다.
- Analog 보드는 nRF-TI SPI 배선이 없다(샘플 6은 `CHO_TI_NO_SPI` 정의). BLE `spiA...` 설정은 FDS에 저장만 되고 TI에는 전달되지 않는다.
- **0420mA Analog 보드에서는 TI 전원을 몇 초씩 켜 두지 않는다.** 커패시터 전력이 바닥나 제품 전체가 꺼진다(사용자 확인). 같은 이유로 운전 중에는 플래시에 저장하지 않는다.
- 아래 SPI1 관련 제약은 RS485 제품 기준이다.
- 샘플 5와 샘플 6은 서로 독립이다. **한 샘플을 위한 수정이 다른 샘플의 컴파일 결과를 바꾸면 안 된다**(26.12.16 사용자 지시). 공유 소스(`source\`, `include\`)를 고칠 때는 `CHO_TI_NO_SPI`(샘플 6만 정의)로 나눈다. 다른 샘플에도 해당하는 버그를 발견하면 같이 고치지 말고 사용자에게 알린다.

## 작업별 상세 문서 (스킬)

해당 작업을 시작하기 전에 먼저 읽는다. 내용이 바뀌면 그 스킬 파일을 고친다.

- `analog-product`: Analog TI와 nRF 샘플 6의 현재 시험 상태, `analog_pwr` 핀과 극성, 부팅과 캘리브레이션
- `rs485-spi-link`: 데이터 흐름, 부팅 순서, 런타임 설정 경로, SPI1 프로토콜
- `spi-cmd-add`: 새 SPI/BLE 명령 추가 절차, 사양서와 코드의 차이. 사양서를 다룰 때 먼저 읽는다.
- `distance-tuning`: 거리 선택과 보정, 근거리 측정 설정값의 근거
- `radar-log-analysis`: 거리 측정 시험 로그 분석 절차

## 빌드와 테스트

**빌드는 사용자가 직접 한다. 빌드나 컴파일을 실행하거나 제안하지 말고, 코드 수정과 변경 요약까지만 한다.**

- 테스트와 린트는 없다. 동작 검증은 사용자가 실제 하드웨어에서 UART 로그와 nRF RTT 로그로 한다.
- IDE는 CCS Theia이고, 실사용 빌드 구성은 `aop`다. `aop`에만 `XWR18XX_AOP_ANTENNA_PATTERN`이 정의되어 있다.
- MSS 빌드 후 단계가 MSS 이미지, radarss 펌웨어, DSS `.bin`을 하나로 묶어 `Out_Of_Box_1843_MSS/aop/out_of_box_1843_aop.bin`을 만든다. 따라서 DSS를 수정하면 DSS와 MSS를 모두 다시 빌드해야 한다.
- 빌드는 `C:/ti/mmwave_sdk_03_05_00_04`를 사용한다. `.ccsproject`에 적힌 03.06은 템플릿 값이다. SDK 드라이버 내부를 확인할 때는 이 경로의 `packages/`를 본다.

## 저장소 주의사항

- 빌드 산출물(`aop/`, `isk/`, `.clangd` 인덱스)이 git에 추적되고 있어 빌드할 때마다 수정 파일로 표시된다. 소스 변경을 확인할 때는 `*.c`, `*.h`, `*.cfg`, `*.cmd`로 범위를 좁힌다.
- `mmw_cli.c`에는 `gMmwDemoAutoCfgCommands[]`가 두 개 있다. 앞쪽은 주석 처리된 옛 버전이고, 뒤쪽이 실제로 쓰인다. Analog 프로젝트도 뒤쪽을 쓴다(앞쪽은 `#if 0`, 26.12.21).
- `gMmwDemoAutoCfgCommands_설명.txt`는 파라미터 설명용으로 쓰고, 그 안의 행 번호는 믿지 않는다.
- 기존 코드는 수정 전 줄을 주석으로 남기고 `//->26.10.23 ...`처럼 날짜를 표시한다. 이 방식을 따른다.

## 커밋 규칙

사용자가 아래처럼 말하면 해당 저장소의 변경 사항을 모두 스테이징(`git add -A`)한 뒤 커밋한다. 빌드 산출물도 함께 커밋하는 것이 기존 방식이다.

| 사용자 지시 | 저장소 경로 | GitHub 저장소 |
|---|---|---|
| "TI 커밋해" | `C:\Users\sandr\workspace_ccstheia` | `WLM_TI_80Ghz_IWR1843AOP_FW` (remote `origin`) |
| "nRF52 커밋해" | `C:\ncs\v2.6.0\samples\SUINTECH_WaterLevelMeter` | `SUINRADAR_PUBLIC` (remote `SUINRadarLevelMeter`) |

- 커밋 메시지는 커밋하는 시점의 날짜와 시간만 `YYMMDD_HH:MM` 형식으로 쓴다. 예: 26년 11월 19일 18시 11분 → `261119_18:11`. 시간은 커밋 직전에 `date`로 확인한다.
- 이 규칙의 커밋 메시지에는 Co-Authored-By 등 다른 줄을 붙이지 않는다.
- 커밋 후 위 표의 remote로 현재 브랜치를 push까지 완료한다(TI: `git push origin master`, nRF52: `git push SUINRadarLevelMeter main`). push가 실패하면 강제 push(`--force`)를 하지 말고 오류 내용을 사용자에게 알린다.
- 완료 후 커밋 해시, 포함된 파일 수, push 결과를 알린다.

## 관련 코드 위치

SPI 링크를 수정할 때는 TI와 nRF 양쪽을 함께 고친다. nRF52 코드(Zephyr/NCS v2.6.0)도 빌드하지 않는다. nRF 코드는 별도 git 저장소(`C:\ncs\v2.6.0\samples\SUINTECH_WaterLevelMeter`)다.

- 샘플: `samples\5_80GD_TI_V1`(RS485), `samples\6_80GA_TI_V1`(Analog). 샘플 5는 `src/main.c`만 링크되고 `src/test_main.c`는 링크되지 않는다.
- 공유 소스: `source\`
- 헤더: `include\` (FDS ID와 기본값은 `cho_fds.h`)
- 보드 정의: `C:\CHOYJ_\my_boards\boards\arm\ti_iwr1843_nrf52_v1\`(RS485), `ti_iwr1843_nrf52_v1_analog\`(Analog, SPI1 없음)
- 프로토콜 사양서(App, nRF, TI 공통): `C:\CHOYJ_\ClaudeAI_CHOYJ\test_sample1_261016.xlsx`. 사용자가 여기에 명령을 추가한 뒤 구현을 요청한다.

공유 소스는 다른 제품도 사용하므로 수정 범위에 주의한다.

- `cho_ble_protocol.c`와 `cho_fds.c`는 샘플 1, 3(60GD)도 링크한다. `cho_test_code_260807.c`는 샘플 5, 6만 링크하고, 샘플 6에서는 SPI 부분이 `CHO_TI_NO_SPI`로 빠진다. 따라서 `cho_ble_protocol.c`에서 호출하는 새 TI SPI 함수에는 `__weak` 스텁이 필요하고, `cho_test_code_260807.c`에 추가하는 SPI 코드는 `#ifndef CHO_TI_NO_SPI` 블록 안에 둔다.
- `cho_ble_protocol_current.c`와 `cho_fds_current.c`는 샘플 2, 4(60GA) 전용이다. 이름과 달리 TI 제품에서는 쓰이지 않으므로 수정하지 않는다.

## 하드웨어와 RTOS 제약

- **MISO로 임의 데이터를 보내지 않는다:** MISO가 1에서 0으로 바뀌는 비트가 1로 읽히는 결함이 있다(미수정). 응답은 온도계 코드만 쓰고, 숫자 응답이 필요하면 새 인코딩을 설계한다.
- **SPI1 태스크는 유휴 상태에서도 양보하지 않는다:** SPI1 태스크 생성 후에도 실행되어야 하는 코드는 우선순위를 3 이상으로 둔다.
- **SPI1에서 DMA를 켜지 않는다:** 빌드에 `DebugP_ASSERT_ENABLED`가 켜져 있어 SDK DMA ISR의 `DebugP_assert(0)`이 R4F 전체를 멈출 수 있다.
- **`MMWDEMO_SPI1_CHUNK_LEN`은 1로 유지한다:** DMA를 쓰지 않는 경로에서는 CS당 2바이트를 받지 못한다.
- **SPI 수신 경로에서 `CLI_write`를 호출하지 않는다:** 느려서 명령 바이트를 놓친다. 응답을 먼저 보내고 로그는 그 뒤에 남긴다. 예외는 매처의 resync 경고뿐이다.
- **nRF 부팅 설정에서 `spiMba`는 항상 마지막에 보낸다:** TI auto-config를 시작시키는 명령이다.
- **`MmwDemo_initTask`의 블로킹 호출을 조심한다:** DPM이나 mmWave 제어 태스크가 post하는 세마포어를 기다리다 멈추면 오류 출력 없이 이후 초기화가 모두 실행되지 않는다. 새 초기화 코드를 UART 초기화 전에 넣어도 실패가 보이지 않는다.
- **`strtok` 충돌을 피한다:** auto-config가 `strtok`를 사용하므로 SPI 경로에서는 argv를 직접 구성한다(`MmwDemo_CLIApplyDynCfg` 참고).
- **TI 단독 리셋은 고려하지 않는다:** 사용자 하드웨어에서는 발생하지 않는다고 확인되었으므로 다시 제기하지 않는다. 다만 `ti_mbf_sync_process()`는 정상 부팅 때 MBF를 복원하는 유일한 경로이므로 제거하면 안 된다.

## 거리 측정 제약

- BLE는 필터를 거치지 않은 값, RS485 Modbus는 헌팅 방지 필터를 거친 값을 쓴다. 의도된 차이이므로 통일하지 않는다.
- `cfarCfg`, `calibDcRangeSig`, nRF의 187mm/10dB 기준은 시험으로 정한 값이다. 바꾸기 전에 `distance-tuning` 스킬의 이유를 확인한다.
- `guiMonitor`의 range profile은 평소 0으로 둔다. 켜면 RTT 로그가 많이 빠진다.
