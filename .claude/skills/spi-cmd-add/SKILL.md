---
name: spi-cmd-add
description: TI와 nRF 양쪽에 새 SPI 런타임 명령(spiM...)과 BLE 명령(spiA...)을 추가하는 절차. 사양서(xlsx)에 새 명령이 추가되어 구현을 요청받았을 때 사용한다.
---

# 새 SPI 명령 추가

`rs485-spi-link` 스킬의 SPI1 프로토콜과 런타임 설정 경로, CLAUDE.md의 하드웨어 제약과 제품별 프로젝트 표를 함께 따른다.

0. 적용 제품을 사용자에게 확인한다. RS485 제품만인지, Analog 제품도 포함하는지 묻는다. 이 절차는 nRF-TI SPI가 있는 RS485 제품이 기준이다.
   - RS485 제품의 수정 위치는 다음과 같다.
     - TI: `Out_Of_Box_1843_MSS`, `out_of_box_1843_dss`
     - nRF: `samples\5_80GD_TI_V1`과 공유 소스
   - Analog 제품은 SPI 배선이 없어 새 명령을 TI에 전달할 수 없다. 포함하는 경우에도 아래 단계별 Analog 항목만 처리한다.
1. TI(RS485 프로젝트): `gMmwDemoSpi1CmdPatterns[]`와 `MMWDEMO_SPI1_CMD_*`에 패턴을 추가하고, `MmwDemo_spi1SlaveTask`의 핸들러 분기를 연결한다. 필요하면 `MMWDEMO_SPI1_CMD_MAX_LEN`도 늘린다.
   - Analog: `Out_Of_Box_1843_MSS_ANALOG`에는 추가하지 않는다. SPI로 받을 방법이 없다.
2. TI(RS485 프로젝트): `mmw_cli.c`에 변경 가능한 테이블 버퍼와 `MmwDemo_CLIUpdate*()`를 추가한다.
   - Analog: 런타임 변경 경로는 필요 없다. 다만 auto-config 테이블의 기본값이 바뀌면 `Out_Of_Box_1843_MSS_ANALOG/mmw_cli.c`에도 같은 기본값을 적용할지 사용자에게 묻는다.
3. nRF `cho_fds.h`: FDS ID와 기본값을 추가한다. 기본값은 TI 테이블의 초기값과 같아야 한다. 현재 사용 범위는 31~40이다.
   - 공유 헤더라 샘플 5와 6에 함께 적용된다.
4. nRF `cho_ble_protocol.c`: `ble_data_parser()`의 `case`와 `ble_spi_dyn_params[]`, `ble_spi_dyn_param()`을 수정한다.
   - 공유 소스라 샘플 6(Analog)도 같은 BLE 명령을 받는다. 다만 FDS에 저장만 하고, SPI 송신은 `__weak` 스텁(`-ENOTSUP`)으로 실패해 로그만 남는다.
   - 새 TI SPI 함수를 호출하면 `__weak` 스텁을 반드시 추가한다.
5. nRF `cho_test_code_260807.c`: `ti_dyn_params[]`와 `ti_spi_format_dyn_cmd()`를 수정한다. 여기에 등록하면 `ti_boot_cfg_send()`가 부팅 때 자동으로 복원한다. `SPI_CMD_MAX_LEN`은 TI와 맞춘다.
   - 새로 넣는 SPI 코드는 모두 `#ifndef CHO_TI_NO_SPI` 블록 안에 둔다. 블록 밖에 두면 샘플 6 빌드가 깨진다.
6. 변경 요약에 다음 두 가지를 적는다.
   - 제품별로 실제 수정한 폴더
   - Analog 제품에서 이 명령이 어떻게 동작하는지(FDS 저장만, TI 미적용 등)

## 사양서와 코드의 차이

사양서를 읽을 때는 셀 메모도 함께 읽는다. 고정 길이 SPI 형식은 G28(`spiMaa`), F33(`spiMga`), F34(`spiMha`)의 메모에 적혀 있다. 코드에서는 `gMmwDemoSpi1CmdPatterns[]`와 `ti_spi_format_dyn_cmd()`가 기준이다.

| 항목 | 사양서 | 코드 |
|---|---|---|
| `spiMh` 셀 예시(B34, E34) | `spiMha1.25` (F34 메모는 `spiMha01.25`) | 5글자 고정 `spiMha01.25` |
| `spiAhL` 응답 예시(C19, D19) | `spiAha15.0` | 소수 둘째 자리까지 `spiAha15.00` |
| `spiAeL` 행의 nRF 열(D13, E13) | `spiAda1`, `spiAdL` | 오타이며 실제는 `spiAea1`, `spiAeL` |
| MBF 임계값 범위 | 0.25~1.00 | nRF, TI 모두 강제하지 않음. SPI 형식상 최대 9.99 |

미해결 `spiAca` 처리 문제는 `rs485-spi-link` 스킬에 있다.
