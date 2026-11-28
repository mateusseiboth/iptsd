// SPDX-License-Identifier: GPL-2.0-or-later

/*
 * Android build (Android.bp): what meson writes into configure.h on Linux.
 *
 * The device presets and the sample config ship read-only on the vendor partition. Drop-in
 * snippets for tuning a device live on /data, so they can be changed without a new build.
 */

#ifndef IPTSD_ANDROID_CONFIGURE_H
#define IPTSD_ANDROID_CONFIGURE_H

#define IPTSD_PRESET_DIR "/vendor/etc/iptsd/presets"
#define IPTSD_CONFIG_FILE "/vendor/etc/iptsd/iptsd.conf"
#define IPTSD_CONFIG_DIR "/data/vendor/iptsd"
#define IPTSD_FORCE_ACCESS_CHECKS 0

#endif // IPTSD_ANDROID_CONFIGURE_H
