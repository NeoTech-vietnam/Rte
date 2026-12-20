#ifndef NEO_RTE_H
#define NEO_RTE_H

#include "Neo_HttpTypes.h"
#include "Neo_CameraTypes.h"
#include "Neo_NetworkTypes.h"

typedef struct {
    Neo_StatusType (*capture)(Neo_FrameType *frame);
    Neo_StatusType (*release)(Neo_BufferTokenType token);
    Neo_StatusType (*info)(Neo_CameraInfoType *info);
    Neo_StatusType (*next)(uint64 after_sequence, uint32 timeout_ms, Neo_FrameType *frame);
} Rte_DevicePortsType;
typedef struct {
    void (*init)(const Neo_CameraInfoType *info);
    void (*captured)(const Neo_FrameType *frame);
    void (*failed)(void);
    void (*opened)(void);
    void (*streamed)(const Neo_FrameType *frame, boolean sent, uint32 send_us);
    Neo_StatusType (*json)(char *text, uint32 capacity, uint32 *length);
} Rte_DiagnosticPortsType;
typedef struct {
    Neo_StatusType (*select_profile)(const char *name);
    Neo_StatusType (*photo)(Neo_FrameType *frame);
    Neo_StatusType (*profile_json)(char *text, uint32 capacity, uint32 *length);
    /** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003], TRACE[SRS_NeoCam_00005],
     *           TRACE[SRS_NeoCam_00006]
     *  @details External network ports of the supervisor: status as JSON text, join and
     *           forget. All three are required; Rte_Init refuses a table without them.
     */
    Neo_StatusType (*network_json)(char *text, uint32 capacity, uint32 *length);
    Neo_StatusType (*join_network)(const char *ssid, const char *password);
    Neo_StatusType (*forget_network)(void);
} Rte_SupervisorPortsType;

Neo_StatusType Rte_Init(const Neo_HttpPortsType *application,
                       const Rte_DevicePortsType *device,
                       const Rte_DiagnosticPortsType *diagnostics,
                       const Rte_SupervisorPortsType *supervisor);
Neo_StatusType Rte_Deinit(void);
const Neo_HttpPortsType *Rte_GetHttpPorts(void);
Neo_StatusType Rte_CameraCapture(Neo_FrameType *frame);
Neo_StatusType Rte_CameraRelease(Neo_BufferTokenType token);
Neo_StatusType Rte_CameraInfo(Neo_CameraInfoType *info);
Neo_StatusType Rte_CameraNext(uint64 after_sequence, uint32 timeout_ms, Neo_FrameType *frame);
Neo_StatusType Rte_CameraPhoto(Neo_FrameType *frame);
Neo_StatusType Rte_CameraRequestProfile(Neo_ProfileIdType profile);
Neo_StatusType Rte_CameraStats(Neo_PipelineStatsType *stats);

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00005], TRACE[SRS_NeoCam_00007]
 *  @details Service for the supervisor: reads the external network link from the Wi-Fi
 *           stack and converts it to the shared network type, which has no passphrase.
 *  @param[out] status Link status; "not configured" with an empty name on failure.
 *  @return  NEO_OK; NEO_E_PARAM for a null pointer; NEO_E_NOT_READY before Rte_Init;
 *           otherwise the status of the Wi-Fi stack.
 */
Neo_StatusType Rte_NetworkStatus(Neo_NetworkStatusType *status);

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003], TRACE[SRS_NeoCam_00007]
 *  @details Service for the supervisor: hands a join request to the Wi-Fi stack. The copy
 *           of the passphrase made for the call is wiped before returning.
 *  @param[in] ssid     Null-terminated network name, at most 32 bytes.
 *  @param[in] password Null-terminated passphrase, at most 63 characters.
 *  @return  NEO_OK; NEO_E_PARAM for a null pointer or a text that is too long;
 *           NEO_E_NOT_READY before Rte_Init; otherwise the status of the Wi-Fi stack.
 */
Neo_StatusType Rte_NetworkJoin(const char *ssid, const char *password);

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00006]
 *  @details Service for the supervisor: asks the Wi-Fi stack to forget the external network.
 *  @return  NEO_OK; NEO_E_NOT_READY before Rte_Init; otherwise the status of the Wi-Fi stack.
 */
Neo_StatusType Rte_NetworkForget(void);

Neo_StatusType Rte_DeviceCapture(Neo_FrameType *frame);
Neo_StatusType Rte_DeviceRelease(Neo_BufferTokenType token);
Neo_StatusType Rte_DeviceInfo(Neo_CameraInfoType *info);
Neo_StatusType Rte_DeviceNext(uint64 after_sequence, uint32 timeout_ms, Neo_FrameType *frame);
Neo_StatusType Rte_SelectProfile(const char *name);
Neo_StatusType Rte_Photo(Neo_FrameType *frame);
Neo_StatusType Rte_ProfileJson(char *text, uint32 capacity, uint32 *length);

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00005]
 *  @details Request of the user interface, routed to the supervisor port network_json.
 *  @param[out] text     Buffer for the JSON text.
 *  @param[in]  capacity Size of the buffer in bytes.
 *  @param[out] length   Number of bytes written.
 *  @return  Status of the supervisor; NEO_E_NOT_READY before Rte_Init.
 */
Neo_StatusType Rte_NetworkJson(char *text, uint32 capacity, uint32 *length);

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003]
 *  @details Request of the user interface, routed to the supervisor port join_network.
 *  @param[in] ssid     Null-terminated network name.
 *  @param[in] password Null-terminated passphrase, only valid during the call.
 *  @return  Status of the supervisor; NEO_E_NOT_READY before Rte_Init.
 */
Neo_StatusType Rte_JoinNetwork(const char *ssid, const char *password);

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00006]
 *  @details Request of the user interface, routed to the supervisor port forget_network.
 *  @return  Status of the supervisor; NEO_E_NOT_READY before Rte_Init.
 */
Neo_StatusType Rte_ForgetNetwork(void);

void Rte_DiagInit(const Neo_CameraInfoType *info);
void Rte_DiagCaptured(const Neo_FrameType *frame);
void Rte_DiagFailed(void);
void Rte_DiagOpened(void);
void Rte_DiagStreamed(const Neo_FrameType *frame, boolean sent, uint32 send_us);
Neo_StatusType Rte_DiagJson(char *text, uint32 capacity, uint32 *length);
uint64 Rte_TimeUs(void);
void Rte_EnterDiagnostics(void);
void Rte_ExitDiagnostics(void);

#endif
