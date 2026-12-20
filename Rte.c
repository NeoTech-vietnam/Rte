#include "Rte.h"
#include "CamIo.h"
#include "CamPipe.h"
#include "EbOs.h"
#include "LocalTime.h"
#include "WifiMgr.h"

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003]
 *  @details The shared network types and the Wi-Fi stack types must agree on the longest
 *           name and passphrase, or Rte_NetworkJoin and Rte_NetworkStatus would cut text.
 */
_Static_assert(NEO_NETWORK_SSID_MAX_LENGTH == WIFIMGR_SSID_MAX_LENGTH, "network name length");
_Static_assert(NEO_NETWORK_PASSWORD_MAX_LENGTH == WIFIMGR_PASSWORD_MAX_LENGTH, "passphrase length");

static EbOs_MutexType diagnostic_lock;
static Neo_HttpPortsType app;
static Rte_DevicePortsType device;
static Rte_DiagnosticPortsType diagnostics;
static Rte_SupervisorPortsType supervisor;

static Neo_StatusType page(char *text, uint32 size, uint32 *length) { return app.page(text, size, length); }
static Neo_StatusType metrics(char *text, uint32 size, uint32 *length) { return app.metrics(text, size, length); }
static Neo_StatusType frame(boolean capture, Neo_FrameType *value) { return app.frame(capture, value); }
static Neo_StatusType release(Neo_BufferTokenType token) { return app.release(token); }
static void opened(void) { app.stream_opened(); }
static Neo_StatusType next(uint64 after, uint32 timeout, Neo_FrameType *value) { return app.stream_next(after, timeout, value); }
static Neo_StatusType photo(Neo_FrameType *value) { return app.photo(value); }
static Neo_StatusType profile(char *text, uint32 size, uint32 *length) { return app.profile(text, size, length); }
static Neo_StatusType select_profile(const char *name) { return app.select_profile(name); }
static void streamed(const Neo_FrameType *value, boolean sent, uint32 send_us) { app.stream_frame(value, sent, send_us); }

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003], TRACE[SRS_NeoCam_00005],
 *           TRACE[SRS_NeoCam_00006]
 *  @details Forwarders that give the HTTP transport the external network ports of the
 *           application: status text, join and forget.
 */
static Neo_StatusType network(char *text, uint32 size, uint32 *length) { return app.network(text, size, length); }
static Neo_StatusType join_network(const char *ssid, const char *password) { return app.join_network(ssid, password); }
static Neo_StatusType forget_network(void) { return app.forget_network(); }

/** @brief   TRACE[NEOCAM-SWS-Rte-003]
 *  @details Port table handed to the HTTP transport. Changed for the external network: it
 *           also carries the network, join_network and forget_network forwarders.
 */
static const Neo_HttpPortsType http_ports = {
    .page = page, .metrics = metrics, .frame = frame, .stream_next = next,
    .photo = photo, .profile = profile, .select_profile = select_profile,
    .release = release, .stream_opened = opened, .stream_frame = streamed,
    .network = network, .join_network = join_network, .forget_network = forget_network
};

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003]
 *  @details Copies a null-terminated text between the shared and the Wi-Fi stack types.
 *  @param[out] out   Buffer of at least limit + 1 bytes; always null-terminated.
 *  @param[in]  text  Null-terminated text to copy.
 *  @param[in]  limit Longest text accepted, without the terminator.
 *  @return  TRUE when the whole text was copied, FALSE when it is longer than limit.
 */
static boolean copy_text(char *out, const char *text, uint32 limit)
{
    uint32 index = 0U;
    for (; index < limit && text[index] != '\0'; ++index) out[index] = text[index];
    out[index] = '\0';
    return text[index] == '\0';
}

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[NEOCAM-SWS-Rte-001]
 *  @details Changed for the external network: a provider table without the application
 *           ports network, join_network and forget_network, or without the supervisor
 *           ports network_json, join_network and forget_network, is refused with
 *           NEO_E_PARAM. The rest of the contract is unchanged.
 */
Neo_StatusType Rte_Init(const Neo_HttpPortsType *application,
                       const Rte_DevicePortsType *device_ports,
                       const Rte_DiagnosticPortsType *diagnostic_ports,
                       const Rte_SupervisorPortsType *supervisor_ports)
{
    if (application == NULL_PTR || application->page == NULL_PTR || application->metrics == NULL_PTR ||
        application->frame == NULL_PTR || application->release == NULL_PTR ||
        application->stream_opened == NULL_PTR || application->stream_frame == NULL_PTR) return NEO_E_PARAM;
    if (application->stream_next == NULL_PTR || application->photo == NULL_PTR ||
        application->profile == NULL_PTR || application->select_profile == NULL_PTR) return NEO_E_PARAM;
    if (application->network == NULL_PTR || application->join_network == NULL_PTR ||
        application->forget_network == NULL_PTR) return NEO_E_PARAM;
    if (device_ports == NULL_PTR || device_ports->capture == NULL_PTR || device_ports->release == NULL_PTR ||
        device_ports->info == NULL_PTR || diagnostic_ports == NULL_PTR || diagnostic_ports->init == NULL_PTR ||
        diagnostic_ports->captured == NULL_PTR || diagnostic_ports->failed == NULL_PTR ||
        diagnostic_ports->opened == NULL_PTR || diagnostic_ports->streamed == NULL_PTR ||
        diagnostic_ports->json == NULL_PTR || device_ports->next == NULL_PTR) return NEO_E_PARAM;
    if (supervisor_ports == NULL_PTR || supervisor_ports->select_profile == NULL_PTR ||
        supervisor_ports->photo == NULL_PTR || supervisor_ports->profile_json == NULL_PTR) return NEO_E_PARAM;
    if (supervisor_ports->network_json == NULL_PTR || supervisor_ports->join_network == NULL_PTR ||
        supervisor_ports->forget_network == NULL_PTR) return NEO_E_PARAM;
    if (diagnostic_lock != NULL_PTR) return NEO_E_STATE;
    Neo_StatusType result = EbOs_MutexCreate(&diagnostic_lock);
    if (result == NEO_OK) {
        app = *application;
        device = *device_ports;
        diagnostics = *diagnostic_ports;
        supervisor = *supervisor_ports;
    }
    return result;
}

Neo_StatusType Rte_Deinit(void)
{
    EbOs_MutexDelete(diagnostic_lock);
    diagnostic_lock = NULL_PTR;
    app = (Neo_HttpPortsType){0};
    device = (Rte_DevicePortsType){0};
    diagnostics = (Rte_DiagnosticPortsType){0};
    supervisor = (Rte_SupervisorPortsType){0};
    return NEO_OK;
}

const Neo_HttpPortsType *Rte_GetHttpPorts(void) { return diagnostic_lock ? &http_ports : NULL_PTR; }
Neo_StatusType Rte_CameraCapture(Neo_FrameType *value) { return Rte_CameraNext(0, 1000, value); }
Neo_StatusType Rte_CameraRelease(Neo_BufferTokenType token) { return diagnostic_lock ? CamPipe_Release(token) : NEO_E_NOT_READY; }
Neo_StatusType Rte_CameraInfo(Neo_CameraInfoType *info) { return diagnostic_lock ? CamIo_GetInfo(info) : NEO_E_NOT_READY; }
Neo_StatusType Rte_CameraNext(uint64 after, uint32 timeout, Neo_FrameType *value) { return diagnostic_lock ? CamPipe_AcquireLatest(after, timeout, value) : NEO_E_NOT_READY; }
Neo_StatusType Rte_CameraPhoto(Neo_FrameType *value) { return diagnostic_lock ? CamPipe_Photo(value) : NEO_E_NOT_READY; }
Neo_StatusType Rte_CameraRequestProfile(Neo_ProfileIdType id) { return diagnostic_lock ? CamPipe_RequestProfile(id) : NEO_E_NOT_READY; }
Neo_StatusType Rte_CameraStats(Neo_PipelineStatsType *stats) { return diagnostic_lock ? CamPipe_GetStats(stats) : NEO_E_NOT_READY; }
/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00005], TRACE[SRS_NeoCam_00007]
 *  @details Implements the contract documented in Rte.h. Unknown values of the Wi-Fi stack
 *           map to "not configured" and to the failure cause "other".
 */
Neo_StatusType Rte_NetworkStatus(Neo_NetworkStatusType *status)
{
    if (status == NULL_PTR) return NEO_E_PARAM;
    *status = (Neo_NetworkStatusType){0};
    if (!diagnostic_lock) return NEO_E_NOT_READY;
    WifiMgr_StationStatusType station;
    Neo_StatusType result = WifiMgr_GetStationStatus(&station);
    if (result != NEO_OK) return result;
    status->state = station.state == WIFIMGR_STATION_CONNECTED ? NEO_NETWORK_CONNECTED
                  : station.state == WIFIMGR_STATION_CONNECTING ? NEO_NETWORK_CONNECTING
                                                                : NEO_NETWORK_NOT_CONFIGURED;
    status->failure = station.failure == WIFIMGR_STATION_FAILURE_NONE ? NEO_NETWORK_FAILURE_NONE
                    : station.failure == WIFIMGR_STATION_FAILURE_NOT_FOUND ? NEO_NETWORK_FAILURE_NOT_FOUND
                    : station.failure == WIFIMGR_STATION_FAILURE_AUTH ? NEO_NETWORK_FAILURE_AUTH
                                                                      : NEO_NETWORK_FAILURE_OTHER;
    (void)copy_text(status->ssid, station.ssid, NEO_NETWORK_SSID_MAX_LENGTH);
    for (uint32 index = 0U; index < 4U; ++index) status->address[index] = station.address[index];
    return NEO_OK;
}
/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003], TRACE[SRS_NeoCam_00007]
 *  @details Implements the contract documented in Rte.h.
 */
Neo_StatusType Rte_NetworkJoin(const char *ssid, const char *password)
{
    if (ssid == NULL_PTR || password == NULL_PTR) return NEO_E_PARAM;
    if (!diagnostic_lock) return NEO_E_NOT_READY;
    WifiMgr_CredentialsType credentials;
    Neo_StatusType result = NEO_E_PARAM;
    if (copy_text(credentials.ssid, ssid, WIFIMGR_SSID_MAX_LENGTH) &&
        copy_text(credentials.password, password, WIFIMGR_PASSWORD_MAX_LENGTH)) {
        result = WifiMgr_JoinNetwork(&credentials);
    }
    /* The Wi-Fi stack keeps what it needs; no passphrase stays on this stack. */
    WifiMgr_WipeCredentials(&credentials);
    return result;
}

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00006]
 *  @details Implements the contract documented in Rte.h.
 */
Neo_StatusType Rte_NetworkForget(void) { return diagnostic_lock ? WifiMgr_ForgetNetwork() : NEO_E_NOT_READY; }

Neo_StatusType Rte_DeviceCapture(Neo_FrameType *value) { return device.capture ? device.capture(value) : NEO_E_NOT_READY; }
Neo_StatusType Rte_DeviceRelease(Neo_BufferTokenType token) { return device.release ? device.release(token) : NEO_E_NOT_READY; }
Neo_StatusType Rte_DeviceInfo(Neo_CameraInfoType *info) { return device.info ? device.info(info) : NEO_E_NOT_READY; }
Neo_StatusType Rte_DeviceNext(uint64 after, uint32 timeout, Neo_FrameType *value) { return device.next ? device.next(after, timeout, value) : NEO_E_NOT_READY; }
Neo_StatusType Rte_SelectProfile(const char *name) { return supervisor.select_profile ? supervisor.select_profile(name) : NEO_E_NOT_READY; }
Neo_StatusType Rte_Photo(Neo_FrameType *value) { return supervisor.photo ? supervisor.photo(value) : NEO_E_NOT_READY; }
Neo_StatusType Rte_ProfileJson(char *text, uint32 size, uint32 *length) { return supervisor.profile_json ? supervisor.profile_json(text, size, length) : NEO_E_NOT_READY; }

/** @brief   TRACE[NEOCAM-SWS-Rte-003], TRACE[SRS_NeoCam_00003], TRACE[SRS_NeoCam_00005],
 *           TRACE[SRS_NeoCam_00006]
 *  @details Route the three external network requests of the user interface to the
 *           supervisor ports. Implement the contracts documented in Rte.h.
 */
Neo_StatusType Rte_NetworkJson(char *text, uint32 size, uint32 *length) { return supervisor.network_json ? supervisor.network_json(text, size, length) : NEO_E_NOT_READY; }
Neo_StatusType Rte_JoinNetwork(const char *ssid, const char *password) { return supervisor.join_network ? supervisor.join_network(ssid, password) : NEO_E_NOT_READY; }
Neo_StatusType Rte_ForgetNetwork(void) { return supervisor.forget_network ? supervisor.forget_network() : NEO_E_NOT_READY; }

void Rte_DiagInit(const Neo_CameraInfoType *info) { if (diagnostics.init) diagnostics.init(info); }
void Rte_DiagCaptured(const Neo_FrameType *value) { if (diagnostics.captured) diagnostics.captured(value); }
void Rte_DiagFailed(void) { if (diagnostics.failed) diagnostics.failed(); }
void Rte_DiagOpened(void) { if (diagnostics.opened) diagnostics.opened(); }
void Rte_DiagStreamed(const Neo_FrameType *value, boolean sent, uint32 send_us) { if (diagnostics.streamed) diagnostics.streamed(value, sent, send_us); }
Neo_StatusType Rte_DiagJson(char *text, uint32 size, uint32 *length) { return diagnostics.json ? diagnostics.json(text, size, length) : NEO_E_NOT_READY; }
uint64 Rte_TimeUs(void) { return LocalTime_GetUs(); }
void Rte_EnterDiagnostics(void) { (void)EbOs_MutexLock(diagnostic_lock, EBOS_WAIT_FOREVER); }
void Rte_ExitDiagnostics(void) { EbOs_MutexUnlock(diagnostic_lock); }
