#ifndef NORTHSTAR_BOOT_ARGS_H
#define NORTHSTAR_BOOT_ARGS_H
#include "northstar/loader_policy.h"
/* Choose the slot with ns_loader_prepare_boot and render "boot-uuid=<uuid> <extra>".
 * Arguments are checked before an attempt is consumed. out and out_slot are
 * written only on NS_OK; on any error the caller must not try a candidate slot.
 * No OS or C library dependency. */
ns_err ns_loader_boot_args(const ns_storage_ops *ops, void *context,
                           const char *path_a, const char *path_b,
                           const char *uuid_a, const char *uuid_b, const char *extra,
                           char *out, size_t capacity, ns_slot *out_slot);
#endif
