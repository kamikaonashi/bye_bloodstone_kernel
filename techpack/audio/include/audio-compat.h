/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _HOLI_AUDIO_COMPAT_H
#define _HOLI_AUDIO_COMPAT_H
#include <linux/string.h>
#include <linux/uio.h>
#include <sound/soc.h>
#include <linux/of_platform.h>
#include <linux/vmalloc.h>
#define SND_SOC_DAIFMT_CBS_CFS SND_SOC_DAIFMT_CBC_CFC
#define SND_SOC_DAIFMT_CBM_CFM SND_SOC_DAIFMT_CBP_CFP
#define SND_SOC_DAIFMT_CBM_CFS SND_SOC_DAIFMT_CBP_CFC
#define SND_SOC_DAIFMT_CBS_CFM SND_SOC_DAIFMT_CBC_CFP
#define SND_SOC_DAI_LINK_NO_HOST 1
#define SND_SOC_DAI_LINK_OPT_HOST 2
#define asoc_rtd_to_cpu snd_soc_rtd_to_cpu
#define asoc_rtd_to_codec snd_soc_rtd_to_codec

struct soc_multi_mixer_control {
	int min, max, platform_max, count;
	unsigned int reg, rreg, shift, rshift, invert;
};
static inline int snd_soc_info_multi_ext(struct snd_kcontrol *kcontrol,
		struct snd_ctl_elem_info *uinfo)
{
	struct soc_multi_mixer_control *mc = (void *)kcontrol->private_value;
	int max = mc->platform_max ?: mc->max;

	uinfo->type = max == 1 && !strnstr(kcontrol->id.name, " Volume", 30) ?
		SNDRV_CTL_ELEM_TYPE_BOOLEAN : SNDRV_CTL_ELEM_TYPE_INTEGER;
	uinfo->count = mc->count;
	uinfo->value.integer.min = 0;
	uinfo->value.integer.max = max;
	return 0;
}
#define SOC_SINGLE_MULTI_EXT(xname, xreg, xshift, xmax, xinvert, xcount, getfn, putfn) \
{ .iface = SNDRV_CTL_ELEM_IFACE_MIXER, .name = xname, \
  .info = snd_soc_info_multi_ext, .get = getfn, .put = putfn, \
  .private_value = (unsigned long)&(struct soc_multi_mixer_control) \
  { .reg = xreg, .shift = xshift, .rshift = xshift, .max = xmax, \
    .count = xcount, .platform_max = xmax, .invert = xinvert } }
/* All retained callers use strlcpy only for bounded string assignment. */
#define strlcpy(dst, src, size) strscpy(dst, src, size)
static inline unsigned long audio_copy_from_iter(void *dst, struct iov_iter *iter,
		unsigned long bytes)
{
	return bytes - copy_from_iter(dst, bytes, iter);
}
static inline unsigned long audio_copy_to_iter(struct iov_iter *iter,
		const void *src, unsigned long bytes)
{
	return bytes - copy_to_iter(src, bytes, iter);
}
#endif
