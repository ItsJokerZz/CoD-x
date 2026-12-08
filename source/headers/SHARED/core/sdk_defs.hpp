#pragma once

extern "C"
{
    int sceKernelSendNotificationRequest(int device, void* request, size_t size, int block);
    const char* sceKernelGetFsSandboxRandomWord();
    int mdbg_service(int command, void* arg1, void* arg2);
    int sceKernelGetModuleList(int32_t* handles, size_t max, size_t* count);
    int sceKernelGetModuleInfo(int32_t handle, void* info);
    int sigaction(int signal, const struct sigaction* action, struct sigaction* previous);
}

struct NotificationRequest
{
    int32_t type;
    int32_t req_id;
    int32_t priority;
    int32_t msg_id;
    int32_t target_id;
    int32_t user_id;
    int32_t unk1;
    int32_t unk2;
    int32_t app_id;
    int32_t error_num;
    int32_t unk3;
    uint8_t use_icon_image_uri;
    char    message[1024];
    char    icon_uri[1024];
    char    unk[1024];
};

inline constexpr int  KERNEL_MODULE = 0x2001;
inline constexpr int  NOTIFICATION_REQUEST = 0;
inline constexpr char NOTIFICATION_ICON[] = "cxml://psnotification/tex_icon_ribbon";
inline constexpr char PS5_MARKER[] = "common/lib/libSceNotification.sprx";
