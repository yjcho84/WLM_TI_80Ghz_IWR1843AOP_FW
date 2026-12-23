---
name: analog-product
description: Analog 출력 제품(Out_Of_Box_1843_MSS_ANALOG, out_of_box_1843_dss_analog, nRF 샘플 6_80GA_TI_V1)의 현재 시험 펌웨어 상태, analog_pwr 전원 핀과 극성, 부팅/캘리브레이션, 시험 스위치 설명. Analog 제품 코드를 읽거나 고치거나 그 로그를 볼 때 먼저 읽는다.
---

# Analog 제품 상세

- **현재 Analog TI는 부팅 후 거리를 1회만 보낸다(26.12.21, `mss_main.c`의 `MMWDEMO_ANALOG_ONE_SHOT_DIST`=1):** 레이더 경로와 DSP를 복원했고, 유효한 점이 처음 나온 프레임에서 `"\r\n<raw mm>,<SNR 0.1dB>\r\n"`(예: `1234,235` = 1234mm, 23.5dB. 보정 전, 앞 줄바꿈은 전원 ON 때의 쓰레기 바이트 분리용. nRF는 284 미만 숫자 줄을 무시)을 Data UART로 한 번 보낸다. 점 선택 기준은 nRF와 같다(raw 284mm = 보정 187mm 이상, SNR 10dB 이상 중 가장 가까운 점, 없으면 최대 SNR). 진단 줄은 `NOOBJ`(프레임은 처리했지만 유효한 점 없음)와 `CFGERR`(센서 시작 실패)이다. 명령 UART는 열지 않고 CLI에 더미 핸들을 준다(`MMWDEMO_CMD_UART_NOT_OPENED`=1). 전송 후에도 레이더는 계속 돈다.
- `MMWDEMO_ANALOG_ONE_SHOT_DIST`를 0으로 하면 26.12.17 시험(`"1234"`/`"5678"` 0.5초 반복, 레이더 없음, DSP 정지)으로 돌아간다.
- **Analog `mmw_cli.c`도 RS485처럼 뒤쪽 `gMmwDemoAutoCfgCommands[]`(464샘플, 근거리 시험값, `calibData 0 1 0x1F0000`)를 쓴다(26.12.21 사용자 지시).** 앞쪽 표(TI 기본값, 256샘플)는 `#if 0`이다. SPI로 바꿀 수 있는 항목은 코드의 기본값으로 바로 실행되며 SPI 대기는 없다.

## SPI가 없는 구성

- Analog 보드는 nRF-TI SPI 배선이 없다. 보드 DTS에서 `&spi1`을 끄고 `ti_1843aop` 노드를 뺐다.
- nRF 샘플 6은 `CMakeLists.txt`에서 `CHO_TI_NO_SPI`를 정의한다. 그래서 공유 소스 `cho_test_code_260807.c`의 TI SPI 코드가 컴파일에서 빠지고, `ti_spi_send_*`는 `cho_ble_protocol.c`의 `__weak` 스텁(`-ENOTSUP`)이 쓰인다.
- 샘플 6의 `main.c`는 `init_spi_t()`, `ti_boot_cfg_send()`, `ti_mbf_sync_process()`를 호출하지 않고, `prj.conf`는 `CONFIG_SPI=n`이다.
- 따라서 Analog 제품에서는 BLE `spiAa`~`spiAi`가 FDS에 저장만 되고 TI에는 전달되지 않는다.
- Analog TI(26.12.15): `mmwdemo_spi1.c` 전체가 `#if 0`이고 `mss_main.c`의 SPI1 초기화·태스크·부팅 설정 대기 블록이 주석 처리되어 있다. 그래서 TI는 기다리지 않고 auto-config 테이블 기본값으로 바로 시작한다. `MmwDemo_initTask`는 우선순위를 올리지 않고 기본값(1)으로 auto-config를 실행한다.
- Analog TI는 정상 동작 로그(배너, `Debug:`, 통계, `[AutoCfg] Done`, `DebugP_log*`)를 주석 처리했다. 오류 메시지와 CLI 명령 응답은 남아 있다.

## TI 전원 (`analog_pwr`)

- Analog 제품은 nRF가 TI 전원을 펄스로 켠다. 펄스 폭은 시험하며 0.1/0.9초 -> 0.2/0.8초 -> 1초 ON / 1초 OFF로 바꿔 왔다(26.12.15). 그래서 부팅 시간을 줄이는 변경이 들어가 있다.
- **현재 샘플 6의 TI 전원(26.12.23, 0420mA Analog 보드용):** 핀 P0.07, **High일 때 TI 전원 ON**(사용자 확인, `ANALOG_PWR_ON_LEVEL`=1), 0.3초 ON(측정) / 5.7초 OFF(측정 안 함) 반복(26.12.23 사용자 지시, `CHO_TEST_ANALOG_PWR_ALWAYS_ON`=0, `ANALOG_PWR_HIGH_TICKS`=3, `ANALOG_PWR_PERIOD_TICKS`=60). 따라서 거리는 6초에 1번 갱신된다. UART1 TX는 P0.20, RX는 P0.04(`pinctrl.dtsi`). nRF는 UART1을 수신만 하고 TI도 명령 UART를 열지 않으므로 TX 핀은 동작에 영향이 없다.
- RS485 보드에서 시험할 때는 P0.06과 `ANALOG_PWR_ON_LEVEL`=0(Low일 때 ON, 사용자 확인)으로 함께 바꾼다(26.12.21 설정).
- RS485 보드 상시 ON 시험(log_n1~n4, 26.12.21): TI 전원 ON부터 첫 거리 수신까지 175.9~176.1ms. 0.3초 ON의 여유는 약 124ms다. 프레임 주기가 1초라 ON마다 첫 프레임 하나만 측정된다(n2는 첫 프레임이 `NOOBJ`였다).
- `CHO_TEST_ANALOG_PWR_ALWAYS_ON` 이력: 26.12.16 시험용 1, 26.12.17 0(1초/1초 펄스), 26.12.21 다시 1, 같은 날 0(1초/1초 반복)을 거쳐 1(계속 Low), 그 뒤 0(0.2초/1.8초 -> 0.3초/1.7초 반복, 사용자 지시), 26.12.23 0.3초/5.7초 반복.

## 부팅 시간과 캘리브레이션

- auto-config 명령 사이 대기(`MMWDEMO_AUTOCFG_CMD_DELAY_TICKS`)는 0이다.
- 부팅 캘리브레이션은 플래시 `0x1F0000`에서 복원한다(`calibData 0 1 0x1F0000`). 복원에 실패하면 저장 없이 전체 캘리브레이션으로 진행한다.
- TI 전원을 몇 초씩 켜 두면 커패시터 전력이 바닥나 제품 전체가 꺼진다(사용자 확인). 그래서 운전 중에는 플래시에 저장하지 않는다. 저장이 끝나지 못한 채 매 부팅 섹터를 지우면 부팅이 느려지고 플래시가 마모되기 때문이다.
- 저장하던 공장 모드 빌드 구성 `aop_factory`(`MMWDEMO_ANALOG_CALIB_FACTORY_SAVE=1`)는 26.12.17 사용자 지시로 삭제했다. 지금은 캘리브레이션을 저장하는 빌드가 없다.
- 복원 데이터를 RadarSS가 거부해 `MMWave_open`이 실패하면 저장 섹터를 한 번 지운다. 그 부팅은 센서가 시작되지 않고, 다음 부팅부터는 저장 없이 전체 캘리브레이션으로 동작한다.
- DC 보정(`calibDcRangeSig`, 16프레임 필요)은 전원 1회 동안 적용되지 않는다.
- `MMWDEMO_ANALOG_TEST_FIXED_DIST`(고정 거리 1.234m 패킷 100ms 반복, 26.12.15)는 26.12.17부터 0이고, 대신 위의 `"1234"`/`"5678"` 루프가 무조건 실행된다.

## nRF 샘플 6 시험 로그

- nRF 샘플 6은 UART1로 받은 바이트를 줄 단위로 RTT에 `TI txt: ...`로 찍는다(공유 소스의 `CHO_TEST_UART1_TEXT_LOG`, `CHO_TI_NO_SPI` 안이라 샘플 5에는 없음. 인쇄 불가 바이트는 `<HH>`). `<raw mm>` 또는 `<raw mm>,<SNR 0.1dB>` 줄은 raw mm와 SNR로 받아(SNR은 RTT 로그에만 표시, 10dB 미만은 `(LOW)`) 보정한 뒤 즉시 BLE 거리로 보낸다(샘플 6 `main.c`의 `CHO_TEST_BLE_TI_TEXT_DIST`, 26.12.17. 26.12.21부터 앱이 알림을 켠 동안 마지막 거리를 1초마다 다시 보낸다. 새 측정값이 아니다). 샘플 6 `prj.conf`는 UART1 수신 바이트를 하드웨어로 센다(`CONFIG_UART_1_NRF_HW_ASYNC`, TIMER2). 인터럽트로 세면 BLE 지연 때 줄 끝 바이트가 다음 수신이나 rx_disable 때까지 늦게 넘어왔다. 또 TI 전원 OFF 때마다 그 ON 구간의 UART1 수신 이벤트(RDY/ERR/OFF)를 ON 기준 ms로 `RXDBG ...` 로그에 찍는다(`CHO_TEST_UART1_RX_TIMELOG`, 26.12.17).
- TI 전원 ON부터 첫 거리 수신까지의 시간은 `TI BOOT on#n: first distance raw=.. mm at .. ms after TI power ON`으로 찍는다(ON마다 1회). 그 ON 구간에 거리를 못 받으면 전원을 끌 때 `TI BOOT on#n: no distance within .. ms`가 나온다(26.12.21).
