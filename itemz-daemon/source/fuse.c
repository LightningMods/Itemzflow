#include "defines.h"
#include "log.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/param.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wvisibility"

// NOTE that max_read will be ignored when mounting so if you want to change it
// then you also have to change the fuse mounting func
// DEBUG
// char* argv[] = { "dummy", "/host", "-o", "allow_other", "-o", "rw", "-o",
// "use_ino", "-o", "direct_io", "-o", "attr_timeout=0.0", "-o",
// "max_read=262144", "-f", "-d", NULL };
// NON-DEBUG
// char* argv[] = { "dummy", "/hostapp", "-o", "allow_other", "-o", "rw", "-o",
// "use_ino", "-o", "direct_io", "-o", "attr_timeout=0.0", "-o",
// "max_read=262144", "-f", NULL };

#include <sys/sysctl.h>

uint32_t sdkVersion = -1;

uint32_t ps4_fw_version(void) {
  // cache the FW Version
  if (0 < sdkVersion) {
    size_t len = 4;
    // sysKernelGetLowerLimitUpdVersion == machdep.lower_limit_upd_version
    // rewrite of sysKernelGetLowerLimitUpdVersion
    sysctlbyname("machdep.lower_limit_upd_version", &sdkVersion, &len, NULL, 0);
  }

  // FW Returned is in HEX
  return (sdkVersion >> 16);
}

int fuse_kernel_patches_505(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x2300B88);
  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x19FC380);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks default prison_priv_check to 0
  kernel_ptr[0x3B219E] = 0;
  kernel_ptr[0x49DFE4] = 0x0F;
  kernel_ptr[0x49DFE5] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49DDDE] = 0xEB;
  kernel_ptr[0x49DDDF] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x4A28EE] = 0xEB;
  kernel_ptr[0x4A28EF] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x4A29E2] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4A2F34] = 0xEB;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4A30F7] = 0xEB;
  kernel_ptr[0x4A30F8] = 0x04;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x4A384C] = 0xEB;
  kernel_ptr[0x4A384D] = 0x00;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4A3BED] = 0xEB;
  kernel_ptr[0x4A3BEE] = 0x04;
  kernel_ptr[0x4A27FC] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x49DDB0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_700(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x2283FBC);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1AA0270);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0xCEE33] = 0;
  kernel_ptr[0x4AEC15] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4AB29E] = 0xEB;
  kernel_ptr[0x4AB29F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x4ACC84] = 0x0;
  kernel_ptr[0x4ACC85] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x4ACD82] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4AD2E2] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4ABE87] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x4AC5DA] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4AC98D] = 0xEB;
  kernel_ptr[0x4AC98E] = 0x04;

  kernel_ptr[0x4ACB9C] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4AB270);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_750(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x2187504);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A9C4F0);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x3F17A6] = 0;
  kernel_ptr[0x4AC075] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4A9B9E] = 0xEB;
  kernel_ptr[0x4A9B9F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x4AF1B4] = 0x0;
  kernel_ptr[0x4AF1B5] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x4AF2B2] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4AF812] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4A8F37] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x4A968A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4A9A3D] = 0xEB;
  kernel_ptr[0x4A9A3E] = 0x04;

  kernel_ptr[0x4AF0BE] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4A9B70);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_800(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x22458EC);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7B738);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x16DA21] = 0;
  kernel_ptr[0x48E895] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49181E] = 0xEB;
  kernel_ptr[0x49181F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x491B94] = 0x0;
  kernel_ptr[0x491B95] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x491C92] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4921E2] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x493127] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49387A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x493C2D] = 0xEB;
  kernel_ptr[0x493C2E] = 0x04;

  kernel_ptr[0x491A9E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4917F0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_850(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x152A3EC);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7B818);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x95196] = 0;
  kernel_ptr[0x4925B5] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49553E] = 0xEB;
  kernel_ptr[0x49553F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x496294] = 0x0;
  kernel_ptr[0x496295] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x496392] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4968E2] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4909F7] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49114A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4914FD] = 0xEB;
  kernel_ptr[0x4914FE] = 0x04;

  kernel_ptr[0x49619E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495510);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_900(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x01B94588); // 0x01B94588

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x01A7F188); // 0x01A7F188
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks
  // default prison_priv_check to 0
  kernel_ptr[0x043BCB6] = 0;
  kernel_ptr[0x0493875] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x049074E] = 0xEB;
  kernel_ptr[0x049074F] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x490AC5] = 0xEB;
  kernel_ptr[0x490AC4] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x0490BC2] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x0491112] = 0x84;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x0492BD7] = 0x85;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x049332A] = 0x84;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x04936DD] = 0xEB;
  kernel_ptr[0x04936DE] = 0x04;
  kernel_ptr[0x04909CE] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x0490720); // 0x0490720
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_903(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x1b90588);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1a7b188);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks
  // default prison_priv_check to 0
  kernel_ptr[0x439bd6] = 0;
  kernel_ptr[0x491775] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x48e64e] = 0xEB;
  kernel_ptr[0x48e64f] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48e9c5] = 0xEB;
  kernel_ptr[0x48e9c4] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48eac2] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x48f012] = 0x84;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x490ad7] = 0x85;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49122a] = 0x84;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4915dd] = 0xEB;
  kernel_ptr[0x4915de] = 0x04;
  kernel_ptr[0x48e8ce] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x48e620);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_950(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x221f654);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1a734a8);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks
  // default prison_priv_check to 0
  kernel_ptr[0x414196] = 0;
  kernel_ptr[0x48ddb5] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x490d3e] = 0xEB;
  kernel_ptr[0x490d3f] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x493385] = 0xEB;
  kernel_ptr[0x493384] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x493482] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4939d2] = 0x84;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x493b97] = 0x85;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x4942ea] = 0x84;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x49469d] = 0xEB;
  kernel_ptr[0x49469e] = 0x04;
  kernel_ptr[0x49328e] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x490d10);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1000(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x225ac98);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1a7b9f8);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks
  // default prison_priv_check to 0
  kernel_ptr[0x3b256] = 0;
  kernel_ptr[0x48e965] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49358e] = 0xEB;
  kernel_ptr[0x49358f] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x4945a5] = 0xEB;
  kernel_ptr[0x4945a4] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x4946a2] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x494bf2] = 0x84;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x493797] = 0x85;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x493eea] = 0x84;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x49429d] = 0xEB;
  kernel_ptr[0x49429e] = 0x04;
  kernel_ptr[0x4944ae] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x493560);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1050(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x2269d68);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1a7bc70);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks
  // default prison_priv_check to 0
  kernel_ptr[0x420976] = 0;
  kernel_ptr[0x48f775] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x495b5e] = 0xEB;
  kernel_ptr[0x495b5f] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48ef65] = 0xEB;
  kernel_ptr[0x48ef64] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48f062] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x48f5b2] = 0x84;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x48e157] = 0x85;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x48e8aa] = 0x84;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x48ec5d] = 0xEB;
  kernel_ptr[0x48ec5e] = 0x04;
  kernel_ptr[0x48ee6e] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495b30);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_672(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x1be9498); // 0x1BE9498

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x01aa0a68); // 0x01A7F188
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks default prison_priv_check to 0
  kernel_ptr[0x270e8e] = 0;
  kernel_ptr[0x4b0c74] = 0x0F;
  kernel_ptr[0x4b0c75] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4af2fe] = 0xEB;
  kernel_ptr[0x4af2ff] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x4aeb14] = 0xEB;
  kernel_ptr[0x4aeb15] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x4aec12] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4AF174] = 0xEB;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4ac086] = 0xEB;
  kernel_ptr[0x4ac087] = 0x04;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x4ac7dc] = 0xEB;
  kernel_ptr[0x4ac7dd] = 0x00;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4acb8d] = 0xEB;
  kernel_ptr[0x4acb8e] = 0x04;
  kernel_ptr[0x4aea2c] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4af2d0); // 0x0490720
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1100(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x22A6828); // 0x01B94588

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x01A7FB98); // 0x01A7F188
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

// default prison_priv_check to 0
  kernel_ptr[0x354D86] = 0;     //sb
  kernel_ptr[0x48F9C5] = 0x84;  //sb

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49499E] = 0xEB;  //sb
  kernel_ptr[0x49499F] = 0x1B;  //sb

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x495EA4] = 0x0;   //sb
  kernel_ptr[0x495EA5] = 0xEB;  //sb

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x495FA2] = 0xEB;  //sb

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4964F2] = 0x84;  //sb

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x0492987] = 0x85; //sb

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x4930DA] = 0x84;  //sb

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x49348D] = 0xEB;  //sb
  kernel_ptr[0x49348E] = 0x04;  //sb

  kernel_ptr[0x495DAE] = 0xB6;  //sb

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x494970); // 0x0490720
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1102(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x022A6828);

  if (*ksuser_enabled == 1)  // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x01A7FB98);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x354DA6] = 0;
  kernel_ptr[0x48F955] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49492E] = 0xEB;
  kernel_ptr[0x49492F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x495E34] = 0x0;
  kernel_ptr[0x495E35] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x0495F32] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x496482] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x492917] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49306A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x49341D] = 0xEB;
  kernel_ptr[0x49341E] = 0x04;

  kernel_ptr[0x495D3E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x494900);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1150(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21AD2AC);

  if (*ksuser_enabled == 1)  // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7F9F8);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x3175E6] = 0;
  kernel_ptr[0x491175] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49514E] = 0xEB;
  kernel_ptr[0x49514F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48FB84] = 0x0;
  kernel_ptr[0x48FB85] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48FC82] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4901D2] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x494137] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49488A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x494C3D] = 0xEB;
  kernel_ptr[0x494C3E] = 0x04;

  kernel_ptr[0x48FA8E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495120);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1200(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21ad2ac);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA48);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x317826] = 0;
  kernel_ptr[0x4913B5] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49538E] = 0xEB;
  kernel_ptr[0x49538F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48FDC4] = 0x0;
  kernel_ptr[0x48FDC5] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48FEC2] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x490412] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x494377] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x494ACA] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x494E7D] = 0xEB;
  kernel_ptr[0x494E7E] = 0x04;

  kernel_ptr[0x48FCCE] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495360);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1250(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21AD2AC);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA48);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks
  // default prison_priv_check to 0
  kernel_ptr[0x317866] = 0;
  kernel_ptr[0x4913F5] = 0x84;
  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4953CE] = 0xEB;
  kernel_ptr[0x4953CF] = 0x1B;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48FE05] = 0xEB;
  kernel_ptr[0x48FE04] = 0x0;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48FF02] = 0xEB;
  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x490452] = 0x84;
  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4943B7] = 0x85;
  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x494B0A] = 0x84;
  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x494EBD] = 0xEB;
  kernel_ptr[0x494EBE] = 0x04;
  kernel_ptr[0x48FD0E] = 0xB6;
  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4953A0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1300(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21ad2ac);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA48);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x317886] = 0;
  kernel_ptr[0x491415] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4953EE] = 0xEB;
  kernel_ptr[0x4953EF] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48FE24] = 0x0;
  kernel_ptr[0x48FE25] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48FF22] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x490472] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4943D7] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x494B2A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x494EDD] = 0xEB;
  kernel_ptr[0x494EDE] = 0x04;

  kernel_ptr[0x48FD2E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4953C0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1302(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21ad2ac);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA48);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x317896] = 0;
  kernel_ptr[0x491425] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4953FE] = 0xEB;
  kernel_ptr[0x4953FF] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x48FE34] = 0x0;
  kernel_ptr[0x48FE35] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x48FF32] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x490482] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4943E7] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x494B3A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x494EED] = 0xEB;
  kernel_ptr[0x494EEE] = 0x04;

  kernel_ptr[0x48FD3E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4953D0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1350(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21AD2AC);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA48);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x317BE6] = 0;
  kernel_ptr[0x491865] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x49583E] = 0xEB;
  kernel_ptr[0x49583F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x490274] = 0x0;
  kernel_ptr[0x490275] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x490372] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x4908C2] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x494826] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x494F7A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x49532D] = 0xEB;
  kernel_ptr[0x49532E] = 0x04;

  kernel_ptr[0x49017E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495810);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1352(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21ad2ac);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA48);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x317FE6] = 0;
  kernel_ptr[0x491C65] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x495C3E] = 0xEB;
  kernel_ptr[0x495C3F] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x490674] = 0x0;
  kernel_ptr[0x490675] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x490772] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x490CC2] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x494C27] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49537A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x49572D] = 0xEB;
  kernel_ptr[0x49572E] = 0x04;

  kernel_ptr[0x49057E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495C10);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1400(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21ad2ac);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA98);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x318296] = 0;
  kernel_ptr[0x491F15] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x495EEE] = 0xEB;
  kernel_ptr[0x495EEF] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x490924] = 0x0;
  kernel_ptr[0x490925] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x490A22] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x490F72] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x494ED7] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x49562A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x4959DD] = 0xEB;
  kernel_ptr[0x4959DE] = 0x04;

  kernel_ptr[0x49082E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x495EC0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}

int fuse_kernel_patches_1402(struct thread *td) {

  void *kernel_base = &((uint8_t *)kernelRdmsr(0xC0000082))[-0x1C0];
  uint8_t *kernel_ptr = (uint8_t *)kernel_base;
  int *ksuser_enabled = (int *)(kernel_base + 0x21ad2ac);

  if (*ksuser_enabled == 1) // kernel already patched
    return 0;

  cpu_disable_wp();
  struct vfsconf *p = (struct vfsconf *)(kernel_base + 0x1A7FA98);
  // suser_enabled in priv_check_cred
  *ksuser_enabled = 1;
  // add jail friendly for fuse file system
  p->vfc_flags = 0x00400000 | 0x00080000;
  // avoid enforce_dev_perms checks

  // default prison_priv_check to 0
  kernel_ptr[0x318606] = 0;
  kernel_ptr[0x4922F5] = 0x84;

  // skip devkit/testkit/dipsw check in fuse_loader
  kernel_ptr[0x4962CE] = 0xEB;
  kernel_ptr[0x4962CF] = 0x1B;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_open_device
  kernel_ptr[0x490D04] = 0x0;
  kernel_ptr[0x490D05] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_close_device
  kernel_ptr[0x490E02] = 0xEB;

  // skip sceSblACMgrIsDebuggerProcess/sceSblACMgrIsSyscoreProcess check in
  // fuse_poll_device
  kernel_ptr[0x491352] = 0x84;

  // skip sceSblACMgrIsSyscoreProcess check in fuse_vfsop_mount
  kernel_ptr[0x4952B7] = 0x85;

  // skip sceSblACMgrIsMinisyscore/unknown check in fuse_vfsop_unmount
  kernel_ptr[0x495A0A] = 0x84;

  // skip sceSblACMgrIsSystemUcred check in fuse_vfsop_statfs
  kernel_ptr[0x495DBD] = 0xEB;
  kernel_ptr[0x495DBE] = 0x04;

  kernel_ptr[0x490C0E] = 0xB6;

  // patch kernel
  cpu_enable_wp();

  int (*fuse_loader)(void *m, int op, void *arg) =
      (void *)(kernel_base + 0x4962A0);
  fuse_loader(NULL, 0, NULL);

  return 0;
}


bool fuse_fw_supported() {
  switch (ps4_fw_version()) {
  case 0x507:
  case 0x505:
    syscall(11, fuse_kernel_patches_505);
    return true;
  case 0x672:
    syscall(11, fuse_kernel_patches_672);
    return true;
  case 0x700:
  case 0x701:
  case 0x702:
    syscall(11, fuse_kernel_patches_700);
    return true;
  case 0x750:
  case 0x751:
  case 0x755:
    syscall(11, fuse_kernel_patches_750);
    return true;
  case 0x800:
  case 0x801:
  case 0x803:
    syscall(11, fuse_kernel_patches_800);
    return true;
  case 0x850:
  case 0x852:
    syscall(11, fuse_kernel_patches_850);
    return true;
  case 0x900:
    syscall(11, fuse_kernel_patches_900);
    return true;
  case 0x903:
  case 0x904:
    syscall(11, fuse_kernel_patches_903);
    return true;
  case 0x950:
  case 0x951:
  case 0x960:
    syscall(11, fuse_kernel_patches_950);
    return true;
  case 0x1000:
  case 0x1001:
    syscall(11, fuse_kernel_patches_1000);
    return true;
  case 0x1050:
  case 0x1070:
  case 0x1071:
    syscall(11, fuse_kernel_patches_1050);
    return true;
  case 0x1100:
    syscall(11, fuse_kernel_patches_1100);
    return true;
  case 0x1102:
    syscall(11, fuse_kernel_patches_1102);
    return true;
  case 0x1150:
  case 0x1152:
    syscall(11, fuse_kernel_patches_1150);
    return true;
  case 0x1200:
  case 0x1202:
    syscall(11, fuse_kernel_patches_1200);
    return true;
  case 0x1250:
  case 0x1252:
    syscall(11, fuse_kernel_patches_1250);
    return true;
  case 0x1300:
    syscall(11, fuse_kernel_patches_1300);
    return true;
  case 0x1302:
  case 0x1304:
    syscall(11, fuse_kernel_patches_1302);
    return true;
  case 0x1350:
    syscall(11, fuse_kernel_patches_1350);
    return true;
  case 0x1352:
    syscall(11, fuse_kernel_patches_1352);
    return true;
  case 0x1400:
    syscall(11, fuse_kernel_patches_1400);
    return true;
  case 0x1402:
  case 0x1404:
    syscall(11, fuse_kernel_patches_1402);
    return true;
  default: {
    log_info("fuse: Unsupported firmware version, exiting ...");
    return false;
  }
  }
}
