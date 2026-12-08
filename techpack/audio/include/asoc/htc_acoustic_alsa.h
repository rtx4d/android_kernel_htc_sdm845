/*
 * Copyright (C) 2012 HTC Corporation.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#ifndef _HTC_ACOUSTIC_ALSA_H_
#define _HTC_ACOUSTIC_ALSA_H_

#include <sound/htc_audio_ioctl.h>

/* DSP modules and parameters of the HTC effects */
#define ADM_MODULE_ONEDOTONE_AUDIO			0x10000135
#define ADM_MODULE_LIMITERCOPP				0x1000012A
#define ADM_MODULE_ID_MISC_EFFECT			0x10030001
#define ADM_COPP_ID_ONEDOTONE_AUDIO			0x10000001
#define ADM_COPP_ID_HTC_HD_AUDIO			0x10000010
#define ADM_COPP_ID_HTC_USB_AUDIO			0x10000011
#define ADM_PARAM_ID_ONEDOTONE_AUDIO_EN			0x10000137
#define ADM_PARAM_ID_LIMITERCOPP_AUDIO_ENABLE		0x1000012C
#define ADM_PARAM_ID_MISC_SET_STEREO_TO_MONO		0x10030081
#define ADM_PARAM_ID_MISC_SET_ACOUSTIC_SHOCK_RAMP	0x10030101
#define ADM_PARAM_ID_MISC_SET_ACOUSTIC_SHOCK_MUTE	0x10030111

#define ADM_COPP_ID_AUDIOZOOM				0x10000008
#define ADM_MODULE_ID_AUDIOZOOM_EFFECT			0x10000047
#define ADM_PARAM_ID_AUDIOZOOM_PARAM			0x10000056

#define AFE_COPP_ID_ADAPTIVE_AUDIO_30			0x10000004

#define HTC_POPP_TOPOLOGY				0x10000002
#define HTC_POPP_HD_TOPOLOGY				0x10000003

/* Ports an effect applies to */
#define SPK_MASK		0x00000001
#define HEADSET_MASK		0x00000002
#define HEADSET441MASK		0x00000004
#define A2DP_MASK		0x00000008
#define USB_MASK		0x00000010
#define MAIN_MIC_MASK		0x00000100

/* Effect flags */
#define COPP_EFFECT		0x00000001
#define POPP_EFFECT		0x00000002
#define HD_SUPPORT		0x00000004
#define SWITCH_CTL		0x00000008
#define ADAPTIVE_SOUND		0x00000010
#define PARAM_CTL		0x00000020

struct htc_effects {
	char effect_name[30];
	uint32_t module_id;
	uint32_t param_id;
	int topology_id;
	int port_mask;
	int flag_mask;
};

struct acoustic_ops {
	void (*set_q6_effect)(int port_id, int topology);
	int (*get_hw_component)(void);
	int (*msm_setparam)(htc_adsp_params_ioctl_t *ctrl);
	int (*get_headsetType)(void);
};

void htc_acoustic_register_ops(struct acoustic_ops *ops);
void htc_set_q6_effect(int port_id, int topology);
int htc_set_asm_effect(void *payload, int total_size, int topology,
		       bool hd_support);
int htc_set_adm_effect(void *payload, int total_size, int topology,
		       bool hd_support, int port_id);

#endif
