#include "lvgl/lvgl.h"
#if defined(USE_SDL)
#include "lvgl/src/drivers/sdl/lv_sdl_window.h"
#else
#include "cluster_protocol.h"
#include <cstring>
#include <sys/socket.h>
#include <sys/un.h>
#endif
#include "ui/cluster_view.h"
#include "cluster_data.h"
#include <unistd.h>

#define SCREEN_RES_X 1024
#define SCREEN_RES_Y 600

#if !defined(USE_SDL)
static int init_gui_ipc_socket() {
    int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK, 0);
    if (fd < 0) return -1;

    struct sockaddr_un addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, CLUSTER_IPC_GUI_SOCK, sizeof(addr.sun_path) - 1);

    unlink(CLUSTER_IPC_GUI_SOCK);
    if (bind(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}
#endif

int main() {
    lv_init();

#if defined(USE_SDL)
    lv_display_t* disp = lv_sdl_window_create(SCREEN_RES_X, SCREEN_RES_Y);
    lv_sdl_window_set_title(disp, "Instrument Cluster & ACC Dashboard");
#else
    lv_display_t* disp = lv_linux_fbdev_create();
    lv_linux_fbdev_set_file(disp, "/dev/fb0");
    int ipc_fd = init_gui_ipc_socket();
#endif

    ClusterView cluster;
    cluster.init();

    ClusterState state;
    state.acc_state = ACCState::STANDBY;
    cluster.update(state);

    int tick = 0;
    while (1) {
#if defined(USE_SDL)
        tick++;
        state.speed_kmh = 60.0f + 20.0f * (tick % 50) / 50.0f;
        state.engine_rpm = 1500.0f + (state.speed_kmh * 25.0f);
        state.acc_state = (tick % 200 < 100) ? ACCState::ACTIVE : ACCState::STANDBY;
        cluster.update(state);
#else
        if (ipc_fd >= 0) {
            Spi_ToCluster_Packet_t pkt;
            bool updated = false;

            while (recv(ipc_fd, &pkt, sizeof(pkt), 0) == static_cast<ssize_t>(sizeof(pkt))) {
                updated = true;
            }

            if (updated) {
                if (pkt.status_flags & SPI_STATUS_180_OK) {
                    apply_acc_status(state,
                                     pkt.status_180.acc_state,
                                     pkt.status_180.vehicle_speed_kmh,
                                     pkt.status_180.set_speed_kmh,
                                     pkt.status_180.target_distance_m,
                                     pkt.status_180.time_gap_level,
                                     pkt.status_180.motor_pwm_duty,
                                     pkt.status_180.warning_flags,
                                     pkt.status_180.alive_crc);
                    state.engine_rpm = 800.0f + (state.speed_kmh * 35.0f);
                }

                if (pkt.status_flags & SPI_STATUS_181_OK) {
                    state.lidar_dist_cm      = pkt.telem_181.lidar_dist_cm;
                    state.ultrasonic_dist_cm = pkt.telem_181.ultrasonic_dist_cm;
                    state.rel_speed_cms      = pkt.telem_181.rel_speed_cms;
                    state.throttle_cmd_pct   = pkt.telem_181.throttle_cmd_pct;
                    state.brake_cmd_pct      = pkt.telem_181.brake_cmd_pct;
                }

                cluster.update(state);
            }
        }
#endif

        uint32_t delay = lv_timer_handler();
        if (delay > 20) delay = 20;  // Evita bloqueos si LVGL devuelve LV_NO_TIMER_READY
        usleep(delay * 1000);
    }

    return 0;
}