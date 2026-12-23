/*
 *   @file  mmw_cli.c
 *
 *   @brief
 *      Mmw (Milli-meter wave) DEMO CLI Implementation
 *
 *  \par
 *  NOTE:
 *      (C) Copyright 2018 Texas Instruments, Inc.
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions
 *  are met:
 *
 *    Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 *    Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the
 *    distribution.
 *
 *    Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 *  "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 *  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 *  A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 *  OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *  SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 *  LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *  DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *  THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *  (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 *  OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/**************************************************************************
 *************************** Include Files ********************************
 **************************************************************************/

/* Standard Include Files. */
#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

/* BIOS/XDC Include Files. */
#include <xdc/runtime/System.h>
#include <ti/sysbios/knl/Task.h>

/* mmWave SDK Include Files: */
#include <ti/common/sys_common.h>
#include <ti/common/mmwave_sdk_version.h>
#include <ti/drivers/uart/UART.h>
#include <ti/control/mmwavelink/mmwavelink.h>
#include <ti/utils/cli/cli.h>
#include <ti/utils/mathutils/mathutils.h>

/* Demo Include Files */
#include <ti/demo/xwr18xx/mmw/include/mmw_config.h>
#include <ti/demo/xwr18xx/mmw/mss/mmw_mss.h>
#include <ti/demo/utils/mmwdemo_adcconfig.h>
#include <ti/demo/utils/mmwdemo_rfparser.h>



/**************************************************************************
 *************************** Local function prototype****************************
 **************************************************************************/

/* CLI Extended Command Functions */
static int32_t MmwDemo_CLICfarCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIMultiObjBeamForming (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLICalibDcRangeSig (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIClutterRemoval (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLISensorStart (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLISensorStop (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIGuiMonSel (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIADCBufCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLICompRangeBiasAndRxChanPhaseCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIMeasureRangeBiasAndRxChanPhaseCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLICfarFovCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIAoAFovCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIExtendedMaxVelocity (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIChirpQualityRxSatMonCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIChirpQualitySigImgMonCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIAnalogMonitorCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLILvdsStreamCfg (int32_t argc, char* argv[]);
static int32_t MmwDemo_CLIConfigDataPort (int32_t argc, char* argv[]);
static void    MmwDemo_CLIAutoConfig (CLI_Cfg* ptrAppCliCfg, uint32_t numAppCliCommands);



/**************************************************************************
 *************************** Extern Definitions *******************************
 **************************************************************************/

extern MmwDemo_MSS_MCB    gMmwMssMCB;

/* mmWave extension command dispatcher: exported by the prebuilt CLI utility
 * library (ti/utils/cli) but not part of its public cli.h. Declared here so
 * MmwDemo_CLIAutoConfig can dispatch commands like channelCfg/profileCfg/
 * chirpCfg/frameCfg the same way CLI_task does. */
extern int32_t CLI_MMWaveExtensionHandler (int32_t argc, char* argv[]);

/**************************************************************************
 *************************** Local Definitions ****************************
 **************************************************************************/

#define MMWDEMO_DATAUART_MAX_BAUDRATE_SUPPORTED 3125000

/* Delay applied between successive gMmwDemoAutoCfgCommands entries. Unlike
 * the Tera Term macro (which paces commands sent over a physical UART link
 * and needs the full "pause_time = 1" second), this path dispatches commands
 * as direct in-memory function calls, so only a short settle time is needed.
 * BIOS Clock tick period is configured as 1000us, so 10 ticks == 10ms. */
//#define MMWDEMO_AUTOCFG_CMD_DELAY_TICKS         10
//->26.12.17 Analog: 공장 저장 모드(빌드 구성 aop_factory, MMWDEMO_ANALOG_CALIB_FACTORY_SAVE) 삭제. aop 펌웨어만 쓴다.

#define MMWDEMO_AUTOCFG_CMD_DELAY_TICKS         0 //->26.12.15 Analog: 명령 간 10ms x 31개 = 310ms 대기 제거 (전원 0.1초 동작). 명령은 메모리 내 함수 호출이고 sensorStart는 자체적으로 완료를 기다린다

/**************************************************************************
 *************************** Local Variables ******************************
 **************************************************************************/

/* Power-up auto configuration: this is the exact command sequence that would
 * otherwise be pasted through a serial terminal / sent by the mmWave Demo
 * Visualizer GUI. It is executed automatically once at boot, ending with
 * sensorStart, so the sensor comes up and starts sensing without waiting for
 * a host to send it over UART. */


#if 0 //->26.12.21 Analog: TI 기본 표(256샘플)는 쓰지 않는다. 아래쪽 표(464샘플, 근거리 시험값)를 쓴다
static char* gMmwDemoAutoCfgCommands[] =
{
    "sensorStop",
    "flushCfg",
    "dfeDataOutputMode 1",
    "channelCfg 15 7 0",
    "adcCfg 2 1",
    "adcbufCfg -1 0 1 1 1",
    "profileCfg 0 77 267 7 57.14 0 0 70 1 256 5209 0 0 30",
    "chirpCfg 0 0 0 0 0 0 0 1",
    "chirpCfg 1 1 0 0 0 0 0 2",
    "chirpCfg 2 2 0 0 0 0 0 4",
    "frameCfg 0 2 16 0 1000 1 0",
    "lowPower 0 0",
    "guiMonitor -1 1 1 0 0 0 1",
    "cfarCfg -1 0 2 8 4 3 0 15 1",
    "cfarCfg -1 1 0 4 2 3 1 15 1",
    "multiObjBeamForming -1 1 0.5",
    "clutterRemoval -1 0",
    "calibDcRangeSig -1 0 -5 8 256",
    "extendedMaxVelocity -1 0",
    "lvdsStreamCfg -1 0 0 0",
    "compRangeBiasAndRxChanPhase 0.0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0",
    "measureRangeBiasAndRxChanPhase 0 1.5 0.2",
    "CQRxSatMonitor 0 3 5 121 0",
    "CQSigImgMonitor 0 127 4",
    "analogMonitor 0 0",
    "aoaFovCfg -1 -90 90 -90 90",
    "cfarFovCfg -1 0 0 19.99",
    "cfarFovCfg -1 1 -1 1.00",
    "calibData 0 0 0",
    "sensorStart"
};
#endif


/* Writable backing store for the multiObjBeamForming entry of
 * gMmwDemoAutoCfgCommands[] (the other entries are read-only string
 * literals). MmwDemo_CLIUpdateMultiObjBeamForming() rewrites it at run time
 * (e.g. on the SPI1 "spiMca<E>b<T.TT>" command) so the table always reflects
 * the value currently applied to the sensor. */
#define MMWDEMO_MULTIOBJBF_CMD_MAX_LEN          48
static char gMmwDemoMultiObjBeamFormingCmd[MMWDEMO_MULTIOBJBF_CMD_MAX_LEN] = "multiObjBeamForming -1 0 0.5";

/* Writable backing store for the frameCfg / lowPower entries. Unlike
 * multiObjBeamForming these cannot change while the sensor runs, so they are
 * only rewritten (SPI1 "spiMaa####" / "spiMba#" sent by the nRF at power-up)
 * before MmwDemo_CLIRunAutoConfig() executes the table. */
#define MMWDEMO_FRAMECFG_CMD_MAX_LEN            48
static char gMmwDemoFrameCfgCmd[MMWDEMO_FRAMECFG_CMD_MAX_LEN] = "frameCfg 0 2 16 0 1000 1 0";
#define MMWDEMO_LOWPOWER_CMD_MAX_LEN            16
static char gMmwDemoLowPowerCmd[MMWDEMO_LOWPOWER_CMD_MAX_LEN] = "lowPower 0 0";

/* Writable backing store for the other run-time updatable entries (SPI1
 * "spiMda#" ~ "spiMia#.#b#.#"). Like multiObjBeamForming they are applied at
 * the next frame boundary and the table entry is rewritten to match. */
#define MMWDEMO_DYNCFG_CMD_MAX_LEN              48
static char gMmwDemoClutterRemovalCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN]  = "clutterRemoval -1 0";
//static char gMmwDemoCalibDcRangeSigCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN] = "calibDcRangeSig -1 1 -5 8 256";
static char gMmwDemoCalibDcRangeSigCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN] = "calibDcRangeSig -1 1 -5 4 256"; //->26.11.24 positiveBinIdx 8->4 (keep 0.2 m target out of DC subtraction)
static char gMmwDemoExtMaxVelocityCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN]  = "extendedMaxVelocity -1 0";
static char gMmwDemoAoaFovCfgCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN]       = "aoaFovCfg -1 -90 90 -90 90";
static char gMmwDemoCfarFovRangeCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN]    = "cfarFovCfg -1 0 0 16.18";
static char gMmwDemoCfarFovDopplerCmd[MMWDEMO_DYNCFG_CMD_MAX_LEN]  = "cfarFovCfg -1 1 -1 1.00";

/* Set once MmwDemo_CLIRunAutoConfig() starts; frameCfg/lowPower updates
 * received after that are ignored. */
static volatile bool gMmwDemoAutoCfgStarted = false;

/* CLI configuration saved by MmwDemo_CLIInit() for MmwDemo_CLIRunAutoConfig(). */
static CLI_Cfg*     gMmwDemoAutoCfgCliCfg = NULL;
static uint32_t     gMmwDemoAutoCfgNumCmds = 0U;

#if 1 //->26.12.21 Analog: 이 표를 사용한다 (SPI 없이도 위 gMmwDemo...Cmd 기본값으로 바로 실행, 대기 없음)
static char* gMmwDemoAutoCfgCommands[] =
{
    "sensorStop",
    "flushCfg",
    "dfeDataOutputMode 1",
    "channelCfg 15 7 0",
    "adcCfg 2 1",
    "adcbufCfg -1 0 1 1 1",
    //"profileCfg 0 77 267 7 57.14 0 0 70 1 464 9442 0 0 30",
    "profileCfg 0 77 267 7 57.14 0 0 70 1 464 9442 0 0 24", //->26.11.05 rxGain 30->24 (near-range saturation test)
    "chirpCfg 0 0 0 0 0 0 0 1",
    "chirpCfg 1 1 0 0 0 0 0 2",
    "chirpCfg 2 2 0 0 0 0 0 4",
    //"frameCfg 0 2 16 0 1000 1 0",
    //"frameCfg 0 2 32 0 100 1 0", //->26.09.02
    gMmwDemoFrameCfgCmd, //->26.10.21 "frameCfg 0 2 16 0 1000 1 0", periodicity set over SPI1 at power-up
    //"lowPower 0 0",
    gMmwDemoLowPowerCmd, //->26.10.21 "lowPower 0 0", adcMode set over SPI1 at power-up
    "guiMonitor -1 1 0 0 0 0 0", //-> 26.11.27 Original
    //"guiMonitor -1 1 1 0 0 0 0", //-> 26.11.27 To check for the presence of a bin-peak at 0.2,0.3,0.4m
    //"cfarCfg -1 0 2 8 4 3 0 15 1",
    "cfarCfg -1 0 2 4 3 2 0 15 1", //->26.11.27 range CFAR winLen 8->4 (cells per side), guard 4->3, noiseDiv 3->2 (CASO: log2(winLen)). 0.2 m target (bin 7) was in the non-cyclic edge zone (guard+win = 12) so only the right window, holding the 2R ghost, was used
    "cfarCfg -1 1 0 4 2 3 1 15 1",
    //"multiObjBeamForming -1 1 0.5",
    gMmwDemoMultiObjBeamFormingCmd, //->26.09.02 "multiObjBeamForming -1 0 0.5", updatable over SPI1
    //"clutterRemoval -1 0",
    gMmwDemoClutterRemovalCmd, //->26.10.23 "clutterRemoval -1 0", updatable over SPI1
    //"calibDcRangeSig -1 0 -5 8 256",
    //"calibDcRangeSig -1 1 -5 8 256", //->26.09.02
    gMmwDemoCalibDcRangeSigCmd, //->26.10.23 "calibDcRangeSig -1 1 -5 8 256", updatable over SPI1 //->26.11.24 "-5 4 256"
    //"extendedMaxVelocity -1 0",
    gMmwDemoExtMaxVelocityCmd, //->26.10.23 "extendedMaxVelocity -1 0", updatable over SPI1
    "lvdsStreamCfg -1 0 0 0",
    "compRangeBiasAndRxChanPhase 0.0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0",
    "measureRangeBiasAndRxChanPhase 0 1.5 0.2",
    "CQRxSatMonitor 0 3 5 121 0",
    "CQSigImgMonitor 0 115 8",
    "analogMonitor 0 0",
    //"aoaFovCfg -1 -90 90 -90 90",
    gMmwDemoAoaFovCfgCmd, //->26.10.23 "aoaFovCfg -1 -90 90 -90 90", updatable over SPI1
    //"cfarFovCfg -1 0 0 16.18",
    gMmwDemoCfarFovRangeCmd, //->26.10.23 "cfarFovCfg -1 0 0 16.18", updatable over SPI1
    //"cfarFovCfg -1 1 -1 1.00",
    gMmwDemoCfarFovDopplerCmd, //->26.10.23 "cfarFovCfg -1 1 -1 1.00", updatable over SPI1
    //"calibData 0 0 0",
    //"calibData 1 0 0x1F0000", /* 공장 모드: 전체 캘리브레이션 후 플래시 저장 (매 부팅 저장) */ //->26.12.17 aop_factory 삭제
    "calibData 0 1 0x1F0000", /* 운전 모드: 플래시에서 복원(부팅 시간 단축). 저장값이 없으면 저장 없이 전체 캘리브레이션 */
    "sensorStart"
};
#endif

/**************************************************************************
 *************************** CLI  Function Definitions **************************
 **************************************************************************/

/**
 *  @b Description
 *  @n
 *      Executes @ref gMmwDemoAutoCfgCommands against the same command
 *      tables that the interactive CLI task uses, so the sensor is
 *      configured and started automatically at power-up instead of
 *      waiting for a host to send the .cfg file over UART. Mirrors the
 *      tokenize-and-dispatch logic of CLI_task() in the SDK's cli.c.
 *
 *  @param[in]  ptrAppCliCfg
 *      Pointer to the application's CLI configuration (its tableEntry[]
 *      holds the demo-specific command handlers, e.g. sensorStart)
 *  @param[in]  numAppCliCommands
 *      Number of valid entries in ptrAppCliCfg->tableEntry[]
 *
 *  @retval
 *      Not Applicable.
 */
static void MmwDemo_CLIAutoConfig (CLI_Cfg* ptrAppCliCfg, uint32_t numAppCliCommands)
{
    char        cmdString[256];
    char*       tokenizedArgs[CLI_MAX_ARGS];
    char*       ptrCLICommand;
    char        delimitter[] = " \r\n";
    uint32_t    argIndex;
    uint32_t    index;
    uint32_t    lineIdx;
    uint32_t    numAutoCfgLines = sizeof(gMmwDemoAutoCfgCommands) / sizeof(gMmwDemoAutoCfgCommands[0]);
    int32_t     cliStatus;

    for (lineIdx = 0U; lineIdx < numAutoCfgLines; lineIdx++)
    {
        /* strtok mutates its input, so work off a writable copy: */
        strncpy (cmdString, gMmwDemoAutoCfgCommands[lineIdx], sizeof(cmdString) - 1);
        cmdString[sizeof(cmdString) - 1] = '\0';

        memset ((void *)&tokenizedArgs, 0, sizeof(tokenizedArgs));
        argIndex      = 0;
        ptrCLICommand = &cmdString[0];
        cliStatus     = -1;

        while (1)
        {
            tokenizedArgs[argIndex] = strtok (ptrCLICommand, delimitter);
            if (tokenizedArgs[argIndex] == NULL)
                break;

            argIndex++;
            if (argIndex >= CLI_MAX_ARGS)
                break;

            ptrCLICommand = NULL;
        }

        if (argIndex == 0)
            continue;

        /* Demo-specific command table first (sensorStart, cfarCfg, ...): */
        for (index = 0; index < numAppCliCommands; index++)
        {
            if (strcmp (ptrAppCliCfg->tableEntry[index].cmd, tokenizedArgs[0]) == 0)
            {
                cliStatus = ptrAppCliCfg->tableEntry[index].cmdHandlerFxn (argIndex, tokenizedArgs);
                break;
            }
        }

        /* Fall back to the mmWave extension table (channelCfg, profileCfg, chirpCfg, frameCfg, ...): */
        if (index == numAppCliCommands)
        {
            cliStatus = CLI_MMWaveExtensionHandler (argIndex, tokenizedArgs);
        }

        if (cliStatus == 0)
        {
            // CLI_write ("[AutoCfg] %s: Done\n", tokenizedArgs[0]); //->26.12.15 Analog: 로그 제거
        }
        else
        {
            CLI_write ("[AutoCfg] %s: Error %d\n", tokenizedArgs[0], cliStatus);
            System_printf ("Error: AutoCfg command '%s' failed with status %d\n",
                            tokenizedArgs[0], cliStatus);
        }

        /* Give the sensor the same settle time between commands that the
         * Tera Term macro's "pause pause_time" provides. */
        // Task_sleep (MMWDEMO_AUTOCFG_CMD_DELAY_TICKS);
#if (MMWDEMO_AUTOCFG_CMD_DELAY_TICKS > 0) //->26.12.15 Analog: 0이면 Task_sleep 호출 자체를 뺀다
        Task_sleep (MMWDEMO_AUTOCFG_CMD_DELAY_TICKS);
#endif
    }
}
/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for the sensor start command
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLISensorStart (int32_t argc, char* argv[])
{
    bool        doReconfig = true;
    int32_t     retVal = 0;

    /*  Only following command syntax will be supported 
        sensorStart
        sensorStart 0
    */
    if (argc == 2)
    {
        doReconfig = (bool) atoi (argv[1]);

        if (doReconfig == true)
        {
            CLI_write ("Error: Reconfig is not supported, only argument of 0 is\n"
                       "(do not reconfig, just re-start the sensor) valid\n");
            return -1;
        }
    }
    else
    {
        /* In case there is no argument for sensorStart, always do reconfig */
        doReconfig = true;
    }

    /***********************************************************************************
     * Do sensor state management to influence the sensor actions
     ***********************************************************************************/

    /* Error checking initial state: no partial config is allowed 
       until the first sucessful sensor start state */
    if ((gMmwMssMCB.sensorState == MmwDemo_SensorState_INIT) || 
         (gMmwMssMCB.sensorState == MmwDemo_SensorState_OPENED))
    {
        MMWave_CtrlCfg ctrlCfg;

        /* need to get number of sub-frames so that next function to check
         * pending state can work */
        CLI_getMMWaveExtensionConfig (&ctrlCfg);
        gMmwMssMCB.objDetCommonCfg.preStartCommonCfg.numSubFrames =
            MmwDemo_RFParser_getNumSubFrames(&ctrlCfg);

        if (MmwDemo_isAllCfgInPendingState() == 0)
        {
            CLI_write ("Error: Full configuration must be provided before sensor can be started "
                       "the first time\n");

            /* Although not strictly needed, bring back to the initial value since we
             * are rejecting this first time configuration, prevents misleading debug. */
            gMmwMssMCB.objDetCommonCfg.preStartCommonCfg.numSubFrames = 0;

            return -1;
        }
    }

    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: Sensor is already started\n");
        return 0;
    }

    if (doReconfig == false)
    {
         /* User intends to issue sensor start without config, check if no
            config was issued after stop and generate error if this is the case. */
         if (MmwDemo_isAllCfgInNonPendingState() == 0)
         {
             /* Message user differently if all config was issued or partial config was
                issued. */
             if (MmwDemo_isAllCfgInPendingState())
             {
                 CLI_write ("Error: You have provided complete new configuration, "
                            "issue \"sensorStart\" (without argument) if you want it to "
                            "take effect\n");
             }
             else
             {
                 CLI_write ("Error: You have provided partial configuration between stop and this "
                            "command and partial configuration cannot be undone."
                            "Issue the full configuration and do \"sensorStart\" \n");
             }
             return -1;
         }
    }
    else
    {
        /* User intends to issue sensor start with full config, check if all config
           was issued after stop and generate error if  is the case. */
        MMWave_CtrlCfg ctrlCfg;

        /* need to get number of sub-frames so that next function to check
         * pending state can work */
        CLI_getMMWaveExtensionConfig (&ctrlCfg);
        gMmwMssMCB.objDetCommonCfg.preStartCommonCfg.numSubFrames =
            MmwDemo_RFParser_getNumSubFrames(&ctrlCfg);
        
        if (MmwDemo_isAllCfgInPendingState() == 0)
        {
            /* Message user differently if no config was issued or partial config was
               issued. */
            if (MmwDemo_isAllCfgInNonPendingState())
            {
                CLI_write ("Error: You have provided no configuration, "
                           "issue \"sensorStart 0\" OR provide "
                           "full configuration and issue \"sensorStart\"\n");
            }
            else
            {
                CLI_write ("Error: You have provided partial configuration between stop and this "
                           "command and partial configuration cannot be undone."
                           "Issue the full configuration and do \"sensorStart\" \n");
            }
            /* Although not strictly needed, bring back to the initial value since we
             * are rejecting this first time configuration, prevents misleading debug. */
            gMmwMssMCB.objDetCommonCfg.preStartCommonCfg.numSubFrames = 0;
            return -1;
        }
    }

    /***********************************************************************************
     * Retreive and check mmwave Open related config before calling openSensor
     ***********************************************************************************/

    /*  Fill demo's MCB mmWave openCfg structure from the CLI configs*/
    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_INIT)
    {
        /* Get the open configuration: */
        CLI_getMMWaveExtensionOpenConfig (&gMmwMssMCB.cfg.openCfg);
        /* call sensor open */
        retVal = MmwDemo_openSensor(true);
        if(retVal != 0)
        {
            return -1;
        }
        gMmwMssMCB.sensorState = MmwDemo_SensorState_OPENED;
    }
    else
    {
        /* openCfg related configurations like chCfg, lowPowerMode, adcCfg
         * are only used on the first sensor start. If they are different
         * on a subsequent sensor start, then generate a fatal error
         * so the user does not think that the new (changed) configuration
         * takes effect, the board needs to be reboot for the new
         * configuration to be applied.
         */
        MMWave_OpenCfg openCfg;
        CLI_getMMWaveExtensionOpenConfig (&openCfg);
        /* Compare openCfg->chCfg*/
        if(memcmp((void *)&gMmwMssMCB.cfg.openCfg.chCfg, (void *)&openCfg.chCfg,
                          sizeof(rlChanCfg_t)) != 0)
        {
            MmwDemo_debugAssert(0);
        }
        
        /* Compare openCfg->lowPowerMode*/
        if(memcmp((void *)&gMmwMssMCB.cfg.openCfg.lowPowerMode, (void *)&openCfg.lowPowerMode,
                          sizeof(rlLowPowerModeCfg_t)) != 0)
        {
            MmwDemo_debugAssert(0);
        }
        /* Compare openCfg->adcOutCfg*/
        if(memcmp((void *)&gMmwMssMCB.cfg.openCfg.adcOutCfg, (void *)&openCfg.adcOutCfg,
                          sizeof(rlAdcOutCfg_t)) != 0)
        {
            MmwDemo_debugAssert(0);
        }
    }

    

    /***********************************************************************************
     * Retrieve mmwave Control related config before calling startSensor
     ***********************************************************************************/
    /* Get the mmWave ctrlCfg from the CLI mmWave Extension */
    if(doReconfig)
    {
        /* if MmwDemo_openSensor has non-first time related processing, call here again*/
        /* call sensor config */
        CLI_getMMWaveExtensionConfig (&gMmwMssMCB.cfg.ctrlCfg);
        retVal = MmwDemo_configSensor();
        if(retVal != 0)
        {
            return -1;
        }
    }
    retVal = MmwDemo_startSensor();
    if(retVal != 0)
    {
        return -1;
    }

    /***********************************************************************************
     * Set the state
     ***********************************************************************************/
    gMmwMssMCB.sensorState = MmwDemo_SensorState_STARTED;
    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for the sensor stop command
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLISensorStop (int32_t argc, char* argv[])
{
    if ((gMmwMssMCB.sensorState == MmwDemo_SensorState_STOPPED) ||
        (gMmwMssMCB.sensorState == MmwDemo_SensorState_INIT) ||
        (gMmwMssMCB.sensorState == MmwDemo_SensorState_OPENED))
    {
        CLI_write ("Ignored: Sensor is already stopped\n");
        return 0;
    }

    MmwDemo_stopSensor();

    MmwDemo_resetStaticCfgPendingState();

    gMmwMssMCB.sensorState = MmwDemo_SensorState_STOPPED;
    return 0;
}

/**
 *  @b Description
 *  @n
 *      Utility function to get sub-frame number
 *
 *  @param[in] argc  Number of arguments
 *  @param[in] argv  Arguments
 *  @param[in] expectedArgc Expected number of arguments
 *  @param[out] subFrameNum Sub-frame Number (0 based)
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIGetSubframe (int32_t argc, char* argv[], int32_t expectedArgc,
                                       int8_t* subFrameNum)
{
    int8_t subframe;
    
    /* Sanity Check: Minimum argument check */
    if (argc != expectedArgc)
    {
        CLI_write ("Error: Invalid usage of the CLI command\n");
        return -1;
    }

    /*Subframe info is always in position 1*/
    subframe = (int8_t) atoi(argv[1]);

    if(subframe >= (int8_t)RL_MAX_SUBFRAMES)
    {
        CLI_write ("Error: Subframe number is invalid\n");
        return -1;
    }

    *subFrameNum = (int8_t)subframe;

    return 0;
}



/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for gui monitoring configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIGuiMonSel (int32_t argc, char* argv[])
{
    MmwDemo_GuiMonSel   guiMonSel;
    int8_t              subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 8, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize the guiMonSel configuration: */
    memset ((void *)&guiMonSel, 0, sizeof(MmwDemo_GuiMonSel));

    /* Populate configuration: */
    guiMonSel.detectedObjects           = atoi (argv[2]);
    guiMonSel.logMagRange               = atoi (argv[3]);
    guiMonSel.noiseProfile              = atoi (argv[4]);
    guiMonSel.rangeAzimuthHeatMap       = atoi (argv[5]);
    guiMonSel.rangeDopplerHeatMap       = atoi (argv[6]);
    guiMonSel.statsInfo                 = atoi (argv[7]);

    MmwDemo_CfgUpdate((void *)&guiMonSel, MMWDEMO_GUIMONSEL_OFFSET,
        sizeof(MmwDemo_GuiMonSel), subFrameNum);

    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for CFAR configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLICfarCfg (int32_t argc, char* argv[])
{
    DPU_CFARCAProc_CfarCfg   cfarCfg;
    uint32_t            procDirection;
    int8_t              subFrameNum;
    float               threshold;

    if(MmwDemo_CLIGetSubframe(argc, argv, 10, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cfarCfg, 0, sizeof(cfarCfg));

    /* Populate configuration: */
    procDirection             = (uint32_t) atoi (argv[2]);
    cfarCfg.averageMode       = (uint8_t) atoi (argv[3]);
    cfarCfg.winLen            = (uint8_t) atoi (argv[4]);
    cfarCfg.guardLen          = (uint8_t) atoi (argv[5]);
    cfarCfg.noiseDivShift     = (uint8_t) atoi (argv[6]);
    cfarCfg.cyclicMode        = (uint8_t) atoi (argv[7]);
    threshold                 = (float) atof (argv[8]);
    cfarCfg.peakGroupingEn    = (uint8_t) atoi (argv[9]);

    if (threshold > 100.0)
    {
        CLI_write("Error: Maximum value for CFAR thresholdScale is 100.0 dB.\n");
        return -1;
    }   
    
    /* threshold is a float value from 0-100dB. It needs to
       be later converted to linear scale (conversion can only be done
       when the number of virtual antennas is known) before passing it
       to CFAR DPU.
       For now, the threshold will be coded in a 16bit integer in the following
       way:
       suppose threshold is a float represented as XYZ.ABC
       it will be saved as a 16bit integer XYZAB       
       that is, 2 decimal cases are saved.*/
    threshold = threshold * MMWDEMO_CFAR_THRESHOLD_ENCODING_FACTOR;   
    cfarCfg.thresholdScale    = (uint16_t) threshold;
    
    /* Save Configuration to use later */     
    if (procDirection == 0)
    {
        MmwDemo_CfgUpdate((void *)&cfarCfg, MMWDEMO_CFARCFGRANGE_OFFSET,
                          sizeof(cfarCfg), subFrameNum);
    }
    else
    {
        MmwDemo_CfgUpdate((void *)&cfarCfg, MMWDEMO_CFARCFGDOPPLER_OFFSET,
                          sizeof(cfarCfg), subFrameNum);
    }
    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for CFAR FOV (Field Of View) configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLICfarFovCfg (int32_t argc, char* argv[])
{
    DPU_CFARCAProc_FovCfg   fovCfg;
    uint32_t            procDirection;
    int8_t              subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 5, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&fovCfg, 0, sizeof(fovCfg));

    /* Populate configuration: */
    procDirection             = (uint32_t) atoi (argv[2]);
    fovCfg.min                = (float) atof (argv[3]);
    fovCfg.max                = (float) atof (argv[4]);

    /* Save Configuration to use later */
    if (procDirection == 0)
    {
        MmwDemo_CfgUpdate((void *)&fovCfg, MMWDEMO_FOVRANGE_OFFSET,
                          sizeof(fovCfg), subFrameNum);
    }
    else
    {
        MmwDemo_CfgUpdate((void *)&fovCfg, MMWDEMO_FOVDOPPLER_OFFSET,
                          sizeof(fovCfg), subFrameNum);
    }
    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for AoA FOV (Field Of View) configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIAoAFovCfg (int32_t argc, char* argv[])
{
    DPU_AoAProc_FovAoaCfg   fovCfg;
    int8_t              subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 6, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&fovCfg, 0, sizeof(fovCfg));

    /* Populate configuration: */
    fovCfg.minAzimuthDeg      = (float) atoi (argv[2]);
    fovCfg.maxAzimuthDeg      = (float) atoi (argv[3]);
    fovCfg.minElevationDeg    = (float) atoi (argv[4]);
    fovCfg.maxElevationDeg    = (float) atoi (argv[5]);

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&fovCfg, MMWDEMO_FOVAOA_OFFSET,
                      sizeof(fovCfg), subFrameNum);
    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for extended maximum velocity configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIExtendedMaxVelocity (int32_t argc, char* argv[])
{
    DPU_AoAProc_ExtendedMaxVelocityCfg   cfg;
    int8_t              subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 3, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cfg, 0, sizeof(cfg));

    /* Populate configuration: */
    cfg.enabled      = (uint8_t) atoi (argv[2]);

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&cfg, MMWDEMO_EXTMAXVEL_OFFSET,
                      sizeof(cfg), subFrameNum);
    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for multi object beam forming configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIMultiObjBeamForming (int32_t argc, char* argv[])
{
    DPU_AoAProc_MultiObjBeamFormingCfg cfg;
    int8_t              subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 4, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cfg, 0, sizeof(cfg));

    /* Populate configuration: */
    cfg.enabled                     = (uint8_t) atoi (argv[2]);
    cfg.multiPeakThrsScal           = (float) atof (argv[3]);

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&cfg, MMWDEMO_MULTIOBJBEAMFORMING_OFFSET,
                      sizeof(cfg), subFrameNum);

    return 0;
}

/**
 *  @b Description
 *  @n
 *      Run-time update of multiObjBeamForming for all sub-frames, i.e. the
 *      equivalent of typing "multiObjBeamForming -1 <enabled> <thrScale>"
 *      on the CLI. The new values are marked pending and are pushed to the
 *      DPC by MmwDemo_processPendingDynamicCfgCommands() at the next frame
 *      boundary, so no sensorStop/sensorStart is needed. On success the
 *      multiObjBeamForming entry of gMmwDemoAutoCfgCommands[] is rewritten
 *      to match.
 *
 *  @param[in] enabledStr   "0" or "1"
 *  @param[in] thrScaleStr  multiPeakThrsScal as a decimal string, e.g. "1.00"
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateMultiObjBeamForming (char* enabledStr, char* thrScaleStr)
{
    char*   argv[4];
    char    cmdString[MMWDEMO_MULTIOBJBF_CMD_MAX_LEN];
    int32_t len;

    len = snprintf (cmdString, sizeof(cmdString), "multiObjBeamForming -1 %s %s",
                    enabledStr, thrScaleStr);
    if ((len < 0) || (len >= (int32_t)sizeof(cmdString)))
    {
        return -1;
    }

    argv[0] = "multiObjBeamForming";
    argv[1] = "-1";
    argv[2] = enabledStr;
    argv[3] = thrScaleStr;

    if (MmwDemo_CLIMultiObjBeamForming (4, argv) != 0)
    {
        return -1;
    }

    strcpy (gMmwDemoMultiObjBeamFormingCmd, cmdString);
    return 0;
}

/**
 *  @b Description
 *  @n
 *      Sets the framePeriodicity of the frameCfg entry of
 *      gMmwDemoAutoCfgCommands[], i.e. "frameCfg 0 2 16 0 <periodMs> 1 0".
 *      Takes effect only if called before @ref MmwDemo_CLIRunAutoConfig.
 *
 *  @param[in] periodMs     Frame periodicity in ms, 100 ~ 1000
 *
 *  @retval
 *      0   - stored, used by this power-up's auto configuration
 *  @retval
 *      1   - ignored, auto configuration has already run
 *  @retval
 *      <0  - invalid value
 */
int32_t MmwDemo_CLIUpdateFramePeriodicity (uint32_t periodMs)
{
    if ((periodMs < 100U) || (periodMs > 1000U))
    {
        return -1;
    }

    if (gMmwDemoAutoCfgStarted)
    {
        return 1;
    }

    snprintf (gMmwDemoFrameCfgCmd, sizeof(gMmwDemoFrameCfgCmd), "frameCfg 0 2 16 0 %u 1 0",
              (unsigned int)periodMs);
    return 0;
}

/**
 *  @b Description
 *  @n
 *      Sets the adcMode of the lowPower entry of gMmwDemoAutoCfgCommands[],
 *      i.e. "lowPower 0 <adcMode>". Takes effect only if called before
 *      @ref MmwDemo_CLIRunAutoConfig.
 *
 *  @param[in] adcMode      0 (regular ADC) or 1 (low power ADC)
 *
 *  @retval
 *      0   - stored, used by this power-up's auto configuration
 *  @retval
 *      1   - ignored, auto configuration has already run
 *  @retval
 *      <0  - invalid value
 */
int32_t MmwDemo_CLIUpdateLowPower (uint32_t adcMode)
{
    if (adcMode > 1U)
    {
        return -1;
    }

    if (gMmwDemoAutoCfgStarted)
    {
        return 1;
    }

    snprintf (gMmwDemoLowPowerCmd, sizeof(gMmwDemoLowPowerCmd), "lowPower 0 %u",
              (unsigned int)adcMode);
    return 0;
}

/**
 *  @b Description
 *  @n
 *      Common part of the run-time updates below: runs the CLI handler with
 *      argv (the new values are marked pending and pushed to the DPC by
 *      MmwDemo_processPendingDynamicCfgCommands() at the next frame boundary,
 *      no sensorStop/sensorStart needed) and, on success, rewrites the matching
 *      gMmwDemoAutoCfgCommands[] entry with the space-joined argv.
 *
 *      argv is built by the caller, not tokenized with strtok, because strtok
 *      is not reentrant and MmwDemo_CLIAutoConfig() (initTask) uses it.
 *
 *  @param[in]  handlerFxn  CLI handler of the command
 *  @param[in]  argc        Number of arguments
 *  @param[in]  argv        Arguments, argv[0] = command name
 *  @param[out] cmdBuf      Table entry backing store to rewrite
 *  @param[in]  cmdBufSize  Size of cmdBuf
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIApplyDynCfg (CLI_CmdHandler handlerFxn, int32_t argc, char* argv[],
                                       char* cmdBuf, uint32_t cmdBufSize)
{
    char        cmdString[MMWDEMO_DYNCFG_CMD_MAX_LEN];
    uint32_t    len = 0U;
    int32_t     n;
    int32_t     i;

    for (i = 0; i < argc; i++)
    {
        n = snprintf (&cmdString[len], sizeof(cmdString) - len, (i == 0) ? "%s" : " %s", argv[i]);
        if ((n < 0) || ((uint32_t)n >= (sizeof(cmdString) - len)))
        {
            return -1;
        }
        len += (uint32_t)n;
    }
    if (len >= cmdBufSize)
    {
        return -1;
    }

    if (handlerFxn (argc, argv) != 0)
    {
        return -1;
    }

    strcpy (cmdBuf, cmdString);
    return 0;
}

/**
 *  @b Description
 *  @n
 *      Run-time update of "clutterRemoval -1 <enabled>".
 *
 *  @param[in] enabled      0 or 1
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateClutterRemoval (uint32_t enabled)
{
    char*   argv[3];

    if (enabled > 1U)
    {
        return -1;
    }

    argv[0] = "clutterRemoval";
    argv[1] = "-1";
    argv[2] = (enabled != 0U) ? "1" : "0";

    return MmwDemo_CLIApplyDynCfg (MmwDemo_CLIClutterRemoval, 3, argv,
                                   gMmwDemoClutterRemovalCmd, sizeof(gMmwDemoClutterRemovalCmd));
}

/**
 *  @b Description
 *  @n
 *      Run-time update of "calibDcRangeSig -1 <enabled> -5 4 256". A changed
 *      configuration restarts the DC range signature calibration (the next
 *      256 chirps, i.e. a few frames, are averaged again).
 *
 *  @param[in] enabled      0 or 1
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateCalibDcRangeSig (uint32_t enabled)
{
    char*   argv[6];

    if (enabled > 1U)
    {
        return -1;
    }

    argv[0] = "calibDcRangeSig";
    argv[1] = "-1";
    argv[2] = (enabled != 0U) ? "1" : "0";
    argv[3] = "-5";
    //argv[4] = "8";
    argv[4] = "4"; //->26.11.24 positiveBinIdx 8->4
    argv[5] = "256";

    return MmwDemo_CLIApplyDynCfg (MmwDemo_CLICalibDcRangeSig, 6, argv,
                                   gMmwDemoCalibDcRangeSigCmd, sizeof(gMmwDemoCalibDcRangeSigCmd));
}

/**
 *  @b Description
 *  @n
 *      Run-time update of "extendedMaxVelocity -1 <enabled>".
 *
 *  @param[in] enabled      0 or 1
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateExtMaxVelocity (uint32_t enabled)
{
    char*   argv[3];

    if (enabled > 1U)
    {
        return -1;
    }

    argv[0] = "extendedMaxVelocity";
    argv[1] = "-1";
    argv[2] = (enabled != 0U) ? "1" : "0";

    return MmwDemo_CLIApplyDynCfg (MmwDemo_CLIExtendedMaxVelocity, 3, argv,
                                   gMmwDemoExtMaxVelocityCmd, sizeof(gMmwDemoExtMaxVelocityCmd));
}

/**
 *  @b Description
 *  @n
 *      Run-time update of
 *      "aoaFovCfg -1 -<minAzimMag> <maxAzim> -<minElevMag> <maxElev>".
 *      The minimums are passed as magnitudes (the SPI command carries no
 *      '-' sign).
 *
 *  @param[in] minAzimMag   |minimum azimuth|, degrees, 0 ~ 90
 *  @param[in] maxAzim      maximum azimuth, degrees, 0 ~ 90
 *  @param[in] minElevMag   |minimum elevation|, degrees, 0 ~ 90
 *  @param[in] maxElev      maximum elevation, degrees, 0 ~ 90
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateAoaFov (uint32_t minAzimMag, uint32_t maxAzim,
                                 uint32_t minElevMag, uint32_t maxElev)
{
    char*   argv[6];
    char    minAzimStr[4];
    char    maxAzimStr[4];
    char    minElevStr[4];
    char    maxElevStr[4];

    if ((minAzimMag > 90U) || (maxAzim > 90U) || (minElevMag > 90U) || (maxElev > 90U))
    {
        return -1;
    }

    snprintf (minAzimStr, sizeof(minAzimStr), "%d", -(int32_t)minAzimMag);
    snprintf (maxAzimStr, sizeof(maxAzimStr), "%u", (unsigned int)maxAzim);
    snprintf (minElevStr, sizeof(minElevStr), "%d", -(int32_t)minElevMag);
    snprintf (maxElevStr, sizeof(maxElevStr), "%u", (unsigned int)maxElev);

    argv[0] = "aoaFovCfg";
    argv[1] = "-1";
    argv[2] = minAzimStr;
    argv[3] = maxAzimStr;
    argv[4] = minElevStr;
    argv[5] = maxElevStr;

    return MmwDemo_CLIApplyDynCfg (MmwDemo_CLIAoAFovCfg, 6, argv,
                                   gMmwDemoAoaFovCfgCmd, sizeof(gMmwDemoAoaFovCfgCmd));
}

/**
 *  @b Description
 *  @n
 *      Run-time update of the range FOV, "cfarFovCfg -1 0 0 <max>".
 *
 *  @param[in] maxX100      maximum range in meters * 100, 100 ~ 2000 (1.00 ~ 20.00)
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateCfarFovRange (uint32_t maxX100)
{
    char*   argv[5];
    char    maxStr[8];

    if ((maxX100 < 100U) || (maxX100 > 2000U))
    {
        return -1;
    }

    snprintf (maxStr, sizeof(maxStr), "%u.%02u",
              (unsigned int)(maxX100 / 100U), (unsigned int)(maxX100 % 100U));

    argv[0] = "cfarFovCfg";
    argv[1] = "-1";
    argv[2] = "0";
    argv[3] = "0";
    argv[4] = maxStr;

    return MmwDemo_CLIApplyDynCfg (MmwDemo_CLICfarFovCfg, 5, argv,
                                   gMmwDemoCfarFovRangeCmd, sizeof(gMmwDemoCfarFovRangeCmd));
}

/**
 *  @b Description
 *  @n
 *      Run-time update of the Doppler (velocity) FOV,
 *      "cfarFovCfg -1 1 -<minMag> <max>". The minimum is passed as a
 *      magnitude (the SPI command carries no '-' sign).
 *
 *  @param[in] minMagX10    |minimum velocity| in m/s * 10, 10 ~ 25 (1.0 ~ 2.5)
 *  @param[in] maxX10       maximum velocity in m/s * 10, 10 ~ 25 (1.0 ~ 2.5)
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
int32_t MmwDemo_CLIUpdateCfarFovDoppler (uint32_t minMagX10, uint32_t maxX10)
{
    char*   argv[5];
    char    minStr[8];
    char    maxStr[8];

    if ((minMagX10 < 10U) || (minMagX10 > 25U) || (maxX10 < 10U) || (maxX10 > 25U))
    {
        return -1;
    }

    snprintf (minStr, sizeof(minStr), "-%u.%u",
              (unsigned int)(minMagX10 / 10U), (unsigned int)(minMagX10 % 10U));
    snprintf (maxStr, sizeof(maxStr), "%u.%u",
              (unsigned int)(maxX10 / 10U), (unsigned int)(maxX10 % 10U));

    argv[0] = "cfarFovCfg";
    argv[1] = "-1";
    argv[2] = "1";
    argv[3] = minStr;
    argv[4] = maxStr;

    return MmwDemo_CLIApplyDynCfg (MmwDemo_CLICfarFovCfg, 5, argv,
                                   gMmwDemoCfarFovDopplerCmd, sizeof(gMmwDemoCfarFovDopplerCmd));
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for DC range calibration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLICalibDcRangeSig (int32_t argc, char* argv[])
{
    DPU_RangeProc_CalibDcRangeSigCfg cfg;
    uint32_t                   log2NumAvgChirps;
    int8_t                     subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 6, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration for DC range signature calibration */
    memset ((void *)&cfg, 0, sizeof(cfg));

    /* Populate configuration: */
    cfg.enabled          = (uint16_t) atoi (argv[2]);
    cfg.negativeBinIdx   = (int16_t)  atoi (argv[3]);
    cfg.positiveBinIdx   = (int16_t)  atoi (argv[4]);
    cfg.numAvgChirps     = (uint16_t) atoi (argv[5]);

    if (cfg.negativeBinIdx > 0)
    {
        CLI_write ("Error: Invalid negative bin index\n");
        return -1;
    }
    if (cfg.positiveBinIdx < 0)
    {
        CLI_write ("Error: Invalid positive bin index\n");
        return -1;
    }	
    if ((cfg.positiveBinIdx - cfg.negativeBinIdx + 1) > DPU_RANGEPROC_SIGNATURE_COMP_MAX_BIN_SIZE)
    {
        CLI_write ("Error: Number of bins exceeds the limit\n");
        return -1;
    }
    log2NumAvgChirps = (uint32_t) mathUtils_ceilLog2(cfg.numAvgChirps);
    if (cfg.numAvgChirps != (1U << log2NumAvgChirps))
    {
        CLI_write ("Error: Number of averaged chirps is not power of two\n");
        return -1;
    }

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&cfg, MMWDEMO_CALIBDCRANGESIG_OFFSET,
                      sizeof(cfg), subFrameNum);

    return 0;
}

/**
 *  @b Description
 *  @n
 *      Clutter removal Configuration
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIClutterRemoval (int32_t argc, char* argv[])
{
    DPC_ObjectDetection_StaticClutterRemovalCfg_Base cfg;
    int8_t              subFrameNum;

    if(MmwDemo_CLIGetSubframe(argc, argv, 3, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration for clutter removal */
    memset ((void *)&cfg, 0, sizeof(cfg));

    /* Populate configuration: */
    cfg.enabled          = (uint16_t) atoi (argv[2]);

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&cfg, MMWDEMO_STATICCLUTTERREMOFVAL_OFFSET,
                      sizeof(cfg), subFrameNum);

    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for data logger set command
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIADCBufCfg (int32_t argc, char* argv[])
{
    MmwDemo_ADCBufCfg   adcBufCfg;
    int8_t              subFrameNum;

    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    if(MmwDemo_CLIGetSubframe(argc, argv, 6, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize the ADC Output configuration: */
    memset ((void *)&adcBufCfg, 0, sizeof(adcBufCfg));

    /* Populate configuration: */
    adcBufCfg.adcFmt          = (uint8_t) atoi (argv[2]);
    adcBufCfg.iqSwapSel       = (uint8_t) atoi (argv[3]);
    adcBufCfg.chInterleave    = (uint8_t) atoi (argv[4]);
    adcBufCfg.chirpThreshold  = (uint8_t) atoi (argv[5]);

    /* This demo is using HWA for 1D processing which does not allow multi-chirp
     * processing */
    if (adcBufCfg.chirpThreshold != 1)
    {
        CLI_write("Error: chirpThreshold must be 1, multi-chirp is not allowed\n");
        return -1;
    }

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&adcBufCfg,
                      MMWDEMO_ADCBUFCFG_OFFSET,
                      sizeof(MmwDemo_ADCBufCfg), subFrameNum);
    return 0;
}


/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for compensation of range bias and channel phase offsets
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLICompRangeBiasAndRxChanPhaseCfg (int32_t argc, char* argv[])
{
    DPU_AoAProc_compRxChannelBiasCfg   cfg;
    int32_t Re, Im;
    int32_t argInd;
    int32_t i;

    /* Sanity Check: Minimum argument check */
    if (argc != (1+1+SYS_COMMON_NUM_TX_ANTENNAS*SYS_COMMON_NUM_RX_CHANNEL*2))
    {
        CLI_write ("Error: Invalid usage of the CLI command\n");
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cfg, 0, sizeof(cfg));

    /* Populate configuration: */
    cfg.rangeBias          = (float) atof (argv[1]);

    argInd = 2;
    for (i=0; i < SYS_COMMON_NUM_TX_ANTENNAS*SYS_COMMON_NUM_RX_CHANNEL; i++)
    {
        Re = (int32_t) (atof (argv[argInd++]) * 32768.);
        MATHUTILS_SATURATE16(Re);
        cfg.rxChPhaseComp[i].real = (int16_t) Re;

        Im = (int32_t) (atof (argv[argInd++]) * 32768.);
        MATHUTILS_SATURATE16(Im);
        cfg.rxChPhaseComp[i].imag = (int16_t) Im;

    }
    /* Save Configuration to use later */
    memcpy((void *) &gMmwMssMCB.objDetCommonCfg.preStartCommonCfg.compRxChanCfg,
           &cfg, sizeof(cfg));

    gMmwMssMCB.objDetCommonCfg.isCompRxChannelBiasCfgPending = 1;

    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for measurement configuration of range bias
 *      and channel phase offsets
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIMeasureRangeBiasAndRxChanPhaseCfg (int32_t argc, char* argv[])
{
    DPC_ObjectDetection_MeasureRxChannelBiasCfg   cfg;

    /* Sanity Check: Minimum argument check */
    if (argc != 4)
    {
        CLI_write ("Error: Invalid usage of the CLI command\n");
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cfg, 0, sizeof(cfg));

    /* Populate configuration: */
    cfg.enabled          = (uint8_t) atoi (argv[1]);
    cfg.targetDistance   = (float) atof (argv[2]);
    cfg.searchWinSize   = (float) atof (argv[3]);

    /* Save Configuration to use later */
    memcpy((void *) &gMmwMssMCB.objDetCommonCfg.preStartCommonCfg.measureRxChannelBiasCfg,
           &cfg, sizeof(cfg));

    gMmwMssMCB.objDetCommonCfg.isMeasureRxChannelBiasCfgPending = 1;

    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for configuring CQ RX Saturation monitor
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIChirpQualityRxSatMonCfg (int32_t argc, char* argv[])
{
    rlRxSatMonConf_t        cqSatMonCfg;

    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    /* Sanity Check: Minimum argument check */
    if (argc != 6)
    {
        CLI_write ("Error: Invalid usage of the CLI command\n");
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cqSatMonCfg, 0, sizeof(rlRxSatMonConf_t));

    /* Populate configuration: */
    cqSatMonCfg.profileIndx                 = (uint8_t) atoi (argv[1]);

    if(cqSatMonCfg.profileIndx < RL_MAX_PROFILES_CNT)
    {

        cqSatMonCfg.satMonSel                   = (uint8_t) atoi (argv[2]);
        cqSatMonCfg.primarySliceDuration        = (uint16_t) atoi (argv[3]);
        cqSatMonCfg.numSlices                   = (uint16_t) atoi (argv[4]);
        cqSatMonCfg.rxChannelMask               = (uint8_t) atoi (argv[5]);

        /* Save Configuration to use later */
        gMmwMssMCB.cqSatMonCfg[cqSatMonCfg.profileIndx] = cqSatMonCfg;

        return 0;
    }
    else
    {
        return -1;
    }
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for configuring CQ Signal & Image band monitor
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIChirpQualitySigImgMonCfg (int32_t argc, char* argv[])
{
    rlSigImgMonConf_t       cqSigImgMonCfg;

    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    /* Sanity Check: Minimum argument check */
    if (argc != 4)
    {
        CLI_write ("Error: Invalid usage of the CLI command\n");
        return -1;
    }

    /* Initialize configuration: */
    memset ((void *)&cqSigImgMonCfg, 0, sizeof(rlSigImgMonConf_t));

    /* Populate configuration: */
    cqSigImgMonCfg.profileIndx              = (uint8_t) atoi (argv[1]);

    if(cqSigImgMonCfg.profileIndx < RL_MAX_PROFILES_CNT)
    {
        cqSigImgMonCfg.numSlices            = (uint8_t) atoi (argv[2]);
        cqSigImgMonCfg.timeSliceNumSamples  = (uint16_t) atoi (argv[3]);

        /* Save Configuration to use later */
        gMmwMssMCB.cqSigImgMonCfg[cqSigImgMonCfg.profileIndx] = cqSigImgMonCfg;

        return 0;
    }
    else
    {
        return -1;
    }
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for enabling analog monitors
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIAnalogMonitorCfg (int32_t argc, char* argv[])
{
    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    /* Sanity Check: Minimum argument check */
    if (argc != 3)
    {
        CLI_write ("Error: Invalid usage of the CLI command\n");
        return -1;
    }

    /* Save Configuration to use later */
    gMmwMssMCB.anaMonCfg.rxSatMonEn = atoi (argv[1]);
    gMmwMssMCB.anaMonCfg.sigImgMonEn = atoi (argv[2]);
    gMmwMssMCB.isAnaMonCfgPending = 1;

    return 0;
}


/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for the High Speed Interface
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLILvdsStreamCfg (int32_t argc, char* argv[])
{
    MmwDemo_LvdsStreamCfg   cfg;
    int8_t                  subFrameNum;

    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    if(MmwDemo_CLIGetSubframe(argc, argv, 5, &subFrameNum) < 0)
    {
        return -1;
    }

    /* Initialize configuration for DC range signature calibration */
    memset ((void *)&cfg, 0, sizeof(MmwDemo_LvdsStreamCfg));

    /* Populate configuration: */
    cfg.isHeaderEnabled = (bool)    atoi(argv[2]);
    cfg.dataFmt         = (uint8_t) atoi(argv[3]);
    cfg.isSwEnabled     = (bool)    atoi(argv[4]);

    /* If both h/w and s/w are enabled, HSI header must be enabled, because
     * we don't allow mixed h/w session without HSI header
     * simultaneously with s/w session with HSI header (s/w session always
     * streams HSI header) */
    if ((cfg.isSwEnabled == true) && (cfg.dataFmt != MMW_DEMO_LVDS_STREAM_CFG_DATAFMT_DISABLED))
    {
        if (cfg.isHeaderEnabled == false)
        {
            CLI_write("Error: header must be enabled when both h/w and s/w streaming are enabled\n");
            return -1;
        }
    }

    /* Save Configuration to use later */
    MmwDemo_CfgUpdate((void *)&cfg,
                      MMWDEMO_LVDSSTREAMCFG_OFFSET,
                      sizeof(MmwDemo_LvdsStreamCfg), subFrameNum);

    return 0;
}



/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for configuring the data port
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIConfigDataPort (int32_t argc, char* argv[])
{
    uint32_t baudrate;
    bool  ackPing;
    UART_Params uartParams;
    uint8_t ackData[16];
    

    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    /* Populate configuration: */
    baudrate = (uint32_t) atoi(argv[1]);
    ackPing = (bool) atoi(argv[2]);

    /* check if requested value is less than max supported value */
    if (baudrate > MMWDEMO_DATAUART_MAX_BAUDRATE_SUPPORTED)
    {
        CLI_write ("Ignored: Invalid baud rate (%d) specified\n",baudrate);
        return 0;
    }

    /* re-open UART port if requested baud rate is different than current */
    if (gMmwMssMCB.cfg.platformCfg.loggingBaudRate != baudrate)
    {
        /* close previous opened handle */
        /* since the sensor is not running at this time, it is safe to close
           the existing port */
        if (gMmwMssMCB.loggingUartHandle != NULL)
        {
            UART_close(gMmwMssMCB.loggingUartHandle);
            gMmwMssMCB.loggingUartHandle = NULL;
        }   
        
        /* Setup the default UART Parameters */
        UART_Params_init(&uartParams);
        uartParams.writeDataMode  = UART_DATA_BINARY;
        uartParams.readDataMode   = UART_DATA_BINARY;
        uartParams.clockFrequency = gMmwMssMCB.cfg.platformCfg.sysClockFrequency;
        uartParams.baudRate       = baudrate;
        uartParams.isPinMuxDone   = 1U;

        /* Open the Logging UART Instance: */
        gMmwMssMCB.loggingUartHandle = UART_open(1, &uartParams);
        if (gMmwMssMCB.loggingUartHandle == NULL)
        {
            CLI_write ("Error: Unable to open the Logging UART Instance\n");
            return -1;
        }
        gMmwMssMCB.cfg.platformCfg.loggingBaudRate = baudrate;
        CLI_write ("Data port baud rate changed to %d\n",baudrate);
    }

    /* regardless of baud rate update, ack back to the host over this UART 
       port if handle is valid and user has requested the ack back */
    if ((gMmwMssMCB.loggingUartHandle != NULL) && (ackPing == true))
    {
        memset(ackData,0xFF,sizeof(ackData));
        UART_writePolling (gMmwMssMCB.loggingUartHandle,
                           (uint8_t*)ackData,
                           sizeof(ackData));
    }

    return 0;
}





/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for querying Demo status
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLIQueryDemoStatus (int32_t argc, char* argv[])
{
    CLI_write ("Sensor State: %d\n",gMmwMssMCB.sensorState);
    CLI_write ("Data port baud rate: %d\n",gMmwMssMCB.cfg.platformCfg.loggingBaudRate);

    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Handler for save/restore calibration data to/from flash
 *
 *  @param[in] argc
 *      Number of arguments
 *  @param[in] argv
 *      Arguments
 *
 *  @retval
 *      Success -   0
 *  @retval
 *      Error   -   <0
 */
static int32_t MmwDemo_CLICalibDataSaveRestore(int32_t argc, char* argv[])
{
    if (gMmwMssMCB.sensorState == MmwDemo_SensorState_STARTED)
    {
        CLI_write ("Ignored: This command is not allowed after sensor has started\n");
        return 0;
    }

    /* Validate inputs */
    if ( ((uint32_t) atoi(argv[1]) == 1) && ((uint32_t) atoi(argv[2] ) == 1))
    {
        CLI_write ("Error: Save and Restore can be enabled only one at a time\n");
        return -1;
    }

    /* Populate configuration: */
    gMmwMssMCB.calibCfg.saveEnable = (uint32_t) atoi(argv[1]);
    gMmwMssMCB.calibCfg.restoreEnable = (uint32_t) atoi(argv[2]);
    sscanf(argv[3], "0x%x", &gMmwMssMCB.calibCfg.flashOffset);

    gMmwMssMCB.isCalibCfgPending = 1;

    return 0;
}

/**
 *  @b Description
 *  @n
 *      This is the CLI Execution Task
 *
 *  @retval
 *      Not Applicable.
 */
void MmwDemo_CLIInit (uint8_t taskPriority)
{
    /* static: MmwDemo_CLIRunAutoConfig() uses its tableEntry[] after this returns */
    static CLI_Cfg  cliCfg;
    char        demoBanner[256];
    uint32_t    cnt;

    /* Create Demo Banner to be printed out by CLI */
                        //"xWR18xx MMW Demo %02d.%02d.%02d.%02d\n"  
    sprintf(&demoBanner[0], 
                       "******************************************\n" \
                       "SEX18xx MMW Demo %02d.%02d.%02d.%02d\n"  \
                       "******************************************\n", 
                        MMWAVE_SDK_VERSION_MAJOR,
                        MMWAVE_SDK_VERSION_MINOR,
                        MMWAVE_SDK_VERSION_BUGFIX,
                        MMWAVE_SDK_VERSION_BUILD
            );

    /* Initialize the CLI configuration: */
    memset ((void *)&cliCfg, 0, sizeof(CLI_Cfg));

    /* Populate the CLI configuration: */
    //cliCfg.cliPrompt                    = "mmwDemo:/>";
    cliCfg.cliPrompt                    = "TI:/>";
    cliCfg.cliBanner                    = demoBanner;
    cliCfg.cliUartHandle                = gMmwMssMCB.commandUartHandle;
    cliCfg.taskPriority                 = taskPriority;
    cliCfg.socHandle                    = gMmwMssMCB.socHandle;
    cliCfg.mmWaveHandle                 = gMmwMssMCB.ctrlHandle;
    cliCfg.enableMMWaveExtension        = 1U;
    cliCfg.usePolledMode                = true;
    cliCfg.overridePlatform             = true;
#if defined(USE_2D_AOA_DPU)
    cliCfg.overridePlatformString       = "xWR18xx_AOP";
#else
    cliCfg.overridePlatformString       = "xWR18xx";
#endif
        
    cnt=0;
    cliCfg.tableEntry[cnt].cmd            = "sensorStart";
    cliCfg.tableEntry[cnt].helpString     = "[doReconfig(optional, default:enabled)]";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLISensorStart;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "sensorStop";
    cliCfg.tableEntry[cnt].helpString     = "No arguments";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLISensorStop;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "guiMonitor";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <detectedObjects> <logMagRange> <noiseProfile> <rangeAzimuthHeatMap> <rangeDopplerHeatMap> <statsInfo>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIGuiMonSel;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "cfarCfg";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <procDirection> <averageMode> <winLen> <guardLen> <noiseDiv> <cyclicMode> <thresholdScale> <peakGroupingEn>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLICfarCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "multiObjBeamForming";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <enabled> <threshold>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIMultiObjBeamForming;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "calibDcRangeSig";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <enabled> <negativeBinIdx> <positiveBinIdx> <numAvgFrames>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLICalibDcRangeSig;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "clutterRemoval";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <enabled>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIClutterRemoval;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "adcbufCfg";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <adcOutputFmt> <SampleSwap> <ChanInterleave> <ChirpThreshold>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIADCBufCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "compRangeBiasAndRxChanPhase";
    cliCfg.tableEntry[cnt].helpString     = "<rangeBias> <Re00> <Im00> <Re01> <Im01> <Re02> <Im02> <Re03> <Im03> <Re10> <Im10> <Re11> <Im11> <Re12> <Im12> <Re13> <Im13> ";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLICompRangeBiasAndRxChanPhaseCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "measureRangeBiasAndRxChanPhase";
    cliCfg.tableEntry[cnt].helpString     = "<enabled> <targetDistance> <searchWin>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIMeasureRangeBiasAndRxChanPhaseCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "aoaFovCfg";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <minAzimuthDeg> <maxAzimuthDeg> <minElevationDeg> <maxElevationDeg>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIAoAFovCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "cfarFovCfg";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <procDirection> <min (meters or m/s)> <max (meters or m/s)>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLICfarFovCfg;
    cnt++;
    cliCfg.tableEntry[cnt].cmd            = "extendedMaxVelocity";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <enabled>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIExtendedMaxVelocity;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "CQRxSatMonitor";
    cliCfg.tableEntry[cnt].helpString     = "<profile> <satMonSel> <priSliceDuration> <numSlices> <rxChanMask>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIChirpQualityRxSatMonCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "CQSigImgMonitor";
    cliCfg.tableEntry[cnt].helpString     = "<profile> <numSlices> <numSamplePerSlice>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIChirpQualitySigImgMonCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "analogMonitor";
    cliCfg.tableEntry[cnt].helpString     = "<rxSaturation> <sigImgBand>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIAnalogMonitorCfg;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "lvdsStreamCfg";
    cliCfg.tableEntry[cnt].helpString     = "<subFrameIdx> <enableHeader> <dataFmt> <enableSW>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLILvdsStreamCfg;
    cnt++;
    
    cliCfg.tableEntry[cnt].cmd            = "configDataPort";
    cliCfg.tableEntry[cnt].helpString     = "<baudrate> <ackPing>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIConfigDataPort;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "queryDemoStatus";
    cliCfg.tableEntry[cnt].helpString     = "";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLIQueryDemoStatus;
    cnt++;

    cliCfg.tableEntry[cnt].cmd            = "calibData";
    cliCfg.tableEntry[cnt].helpString    = "<save enable> <restore enable> <Flash offset>";
    cliCfg.tableEntry[cnt].cmdHandlerFxn  = MmwDemo_CLICalibDataSaveRestore;
    cnt++;

    /* Open the CLI: */
    if (CLI_open (&cliCfg) < 0)
    {
        System_printf ("Error: Unable to open the CLI\n");
        return;
    }
    // System_printf ("Debug: CLI is operational\n"); //->26.12.15 Analog: 로그 제거

    /* The power-up auto configuration is no longer run from here: the
     * caller first lets the nRF set frameCfg/lowPower over SPI1, then calls
     * MmwDemo_CLIRunAutoConfig(). */
    gMmwDemoAutoCfgCliCfg  = &cliCfg;
    gMmwDemoAutoCfgNumCmds = cnt;

    return;
}

/**
 *  @b Description
 *  @n
 *      Automatically runs the sensor configuration sequence at power-up
 *      (through sensorStart) instead of waiting for a host to send it over
 *      UART. Must be called once, after @ref MmwDemo_CLIInit.
 *
 *  @retval
 *      Not Applicable.
 */
void MmwDemo_CLIRunAutoConfig (void)
{
    if (gMmwDemoAutoCfgCliCfg == NULL)
    {
        System_printf ("Error: MmwDemo_CLIRunAutoConfig - CLI not initialized\n");
        return;
    }

    gMmwDemoAutoCfgStarted = true;
    MmwDemo_CLIAutoConfig (gMmwDemoAutoCfgCliCfg, gMmwDemoAutoCfgNumCmds);
}
