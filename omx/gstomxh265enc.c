/*
 * Copyright (c) 2016, The Linux Foundation. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation
 * version 2.1 of the License.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301 USA
 *
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gst/gst.h>
#include "gstomxh265enc.h"

#include <OMX_QCOMExtns.h>

GST_DEBUG_CATEGORY_STATIC (gst_omx_h265_enc_debug_category);
#define GST_CAT_DEFAULT gst_omx_h265_enc_debug_category

/* prototypes */

static gboolean gst_omx_h265_enc_set_format (GstOMXVideoEnc * enc,
    GstOMXPort * port, GstVideoCodecState * state);
static GstCaps *gst_omx_h265_enc_get_caps (GstOMXVideoEnc * enc,
    GstOMXPort * port, GstVideoCodecState * state);
static GstFlowReturn gst_omx_h265_enc_handle_output_frame (GstOMXVideoEnc *
    self, GstOMXPort * port, GstOMXBuffer * buf, GstVideoCodecFrame * frame);
static gboolean gst_omx_h265_enc_flush (GstVideoEncoder * enc);
static gboolean gst_omx_h265_enc_stop (GstVideoEncoder * enc);
static void gst_omx_h265_enc_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec);
static void gst_omx_h265_enc_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec);
enum
{
  PROP_0,
  PROP_INLINESPSPPSHEADERS,
  PROP_PERIODICITYOFIDRFRAMES,
  PROP_INTERVALOFCODINGINTRAFRAMES,
  PROP_MULTISLICE_MODE,
  PROP_MULTISLICE_VALUE,
  PROP_MULTSLICEINFO_EXTRADATA
};


/* class initialization */

#define DEBUG_INIT \
  GST_DEBUG_CATEGORY_INIT (gst_omx_h265_enc_debug_category, "omxh265enc", 0, \
      "debug category for gst-omx video encoder base class");

#define GST_OMX_H265_ENC_INLINE_SPS_PPS_HEADERS_DEFAULT      TRUE
#define GST_OMX_H265_ENC_INTERVAL_OF_CODING_INTRA_FRAMES_DEFAULT 25
#define GST_OMX_H265_ENC_PERIODICITY_OF_IDR_FRAMES_DEFAULT    4
#define GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_MODE_DEFAULT GST_OMX_H265_ENC_SLICE_MODE_DISABLE
#define GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_VALUE_DEFAULT 2048
#define GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_INFO_EXTRADATA_DEFAULT  FALSE

#define GST_OMX_H265_ENC_SLICE_MODE_TYPE (gst_omx_h265_enc_slice_mode_get_type())

static GType
gst_omx_h265_enc_slice_mode_get_type(void)
{
  static const GEnumValue multislice_mode_types[] = {
    {GST_OMX_H265_ENC_SLICE_MODE_DISABLE, "disable multi-slice", "disable"},
    {GST_OMX_H265_ENC_SLICE_MODE_BITS, "multi-slice based on slice size in bits", "bits"},
    {0, NULL, NULL},
  };

  static gsize mode = 0;
  if ( g_once_init_enter( &mode ) ) {
    GType _mode = g_enum_register_static ("GstOMXH265EncSliceModes", multislice_mode_types);
    g_once_init_leave( &mode, _mode);
  }
  return (GType) mode;
}

#define parent_class gst_omx_h265_enc_parent_class
G_DEFINE_TYPE_WITH_CODE (GstOMXH265Enc, gst_omx_h265_enc,
    GST_TYPE_OMX_VIDEO_ENC, DEBUG_INIT);

static void
gst_omx_h265_enc_class_init (GstOMXH265EncClass * klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);
  GstOMXVideoEncClass *videoenc_class = GST_OMX_VIDEO_ENC_CLASS (klass);
  GstVideoEncoderClass *basevideoenc_class = GST_VIDEO_ENCODER_CLASS (klass);
  videoenc_class->set_format = GST_DEBUG_FUNCPTR (gst_omx_h265_enc_set_format);
  videoenc_class->get_caps = GST_DEBUG_FUNCPTR (gst_omx_h265_enc_get_caps);
  
  gobject_class->set_property = gst_omx_h265_enc_set_property;
  gobject_class->get_property = gst_omx_h265_enc_get_property;

  g_object_class_install_property (gobject_class, PROP_INLINESPSPPSHEADERS,
      g_param_spec_boolean ("inline-header",
          "Inline SPS/PPS headers before IDR",
          "Inline SPS/PPS header before IDR",
          GST_OMX_H265_ENC_INLINE_SPS_PPS_HEADERS_DEFAULT,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS |
          GST_PARAM_MUTABLE_READY));

  g_object_class_install_property (gobject_class, PROP_MULTSLICEINFO_EXTRADATA,
      g_param_spec_boolean ("multisliceinfo-extradata-enable",
          "multisliceinfo-extradata-enable",
          "Multislice info extradata enable",
          GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_INFO_EXTRADATA_DEFAULT,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS |
          GST_PARAM_MUTABLE_READY));

  g_object_class_install_property (gobject_class, PROP_PERIODICITYOFIDRFRAMES,
      g_param_spec_uint ("periodicty-idr", "Target Bitrate",
          "Periodicity of IDR frames",
          0, G_MAXUINT,
          GST_OMX_H265_ENC_PERIODICITY_OF_IDR_FRAMES_DEFAULT,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS |
          GST_PARAM_MUTABLE_READY));

  g_object_class_install_property (gobject_class, PROP_INTERVALOFCODINGINTRAFRAMES,
      g_param_spec_uint ("interval-intraframes",
          "Interval of coding Intra frames",
          "Interval of coding Intra frames", 0,
          G_MAXUINT,
          GST_OMX_H265_ENC_INTERVAL_OF_CODING_INTRA_FRAMES_DEFAULT,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS |
          GST_PARAM_MUTABLE_READY));

  g_object_class_install_property (gobject_class, PROP_MULTISLICE_MODE,
      g_param_spec_enum ("multislice-mode",
          "Multi slice mode",
          "Multi slice mode",
          GST_OMX_H265_ENC_SLICE_MODE_TYPE,
          GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_MODE_DEFAULT,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS |
          GST_PARAM_MUTABLE_READY));

  g_object_class_install_property (gobject_class, PROP_MULTISLICE_VALUE,
      g_param_spec_uint ("multislice-value",
          "Multi slice value based on multi-slice mode",
          "Multi slice value based on multi-slice mode", 0,
          G_MAXUINT,
          GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_VALUE_DEFAULT,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS |
          GST_PARAM_MUTABLE_READY));
  basevideoenc_class->flush = gst_omx_h265_enc_flush;
  basevideoenc_class->stop = gst_omx_h265_enc_stop;
  videoenc_class->cdata.default_src_template_caps = "video/x-h265,"
      "width=(int) [ 16, 4096 ], " "height=(int) [ 16, 4096 ]";

  videoenc_class->handle_output_frame =
      GST_DEBUG_FUNCPTR (gst_omx_h265_enc_handle_output_frame);
  gst_element_class_set_static_metadata (element_class,
      "OpenMAX H.265 Video Encoder",
      "Codec/Encoder/Video",
      "Encode H.265 video streams",
      "Sebastian Dröge <sebastian.droege@collabora.co.uk>");

  gst_omx_set_default_role (&videoenc_class->cdata, "video_encoder.hevc");

}

static void
gst_omx_h265_enc_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (object);
  switch (prop_id) {
    case PROP_INLINESPSPPSHEADERS:
      self->inline_sps_pps_headers = g_value_get_boolean (value);
      break;
    case PROP_PERIODICITYOFIDRFRAMES:
      self->periodicty_idr = g_value_get_uint (value);
      break;
    case PROP_INTERVALOFCODINGINTRAFRAMES:
      self->interval_intraframes = g_value_get_uint (value);
      break;
    case PROP_MULTISLICE_MODE:
      self->multislice_mode = (GstOMXH265EncSliceMode)g_value_get_enum (value);
      break;
    case PROP_MULTISLICE_VALUE:
      self->multislice_value = g_value_get_uint (value);
      break;
    case PROP_MULTSLICEINFO_EXTRADATA:
      self->multisliceinfo_extradata_enable = g_value_get_boolean (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}
static void
gst_omx_h265_enc_get_property (GObject * object, guint prop_id, GValue * value,
    GParamSpec * pspec)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (object);
  switch (prop_id) {
   case PROP_INLINESPSPPSHEADERS:
      g_value_set_boolean (value, self->inline_sps_pps_headers);
      break;
   case PROP_PERIODICITYOFIDRFRAMES:
      g_value_set_uint (value, self->periodicty_idr);
      break;
   case PROP_INTERVALOFCODINGINTRAFRAMES:
      g_value_set_uint (value, self->interval_intraframes);
      break;
    case PROP_MULTISLICE_MODE:
      g_value_set_enum (value, self->multislice_mode);
      break;
    case PROP_MULTISLICE_VALUE:
      g_value_set_uint (value, self->multislice_value);
      break;
    case PROP_MULTSLICEINFO_EXTRADATA:
      g_value_set_boolean (value, self->multisliceinfo_extradata_enable);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_omx_h265_enc_init (GstOMXH265Enc * self)
{
  self->inline_sps_pps_headers =
      GST_OMX_H265_ENC_INLINE_SPS_PPS_HEADERS_DEFAULT;
  self->periodicty_idr =
      GST_OMX_H265_ENC_PERIODICITY_OF_IDR_FRAMES_DEFAULT;
  self->interval_intraframes =
      GST_OMX_H265_ENC_INTERVAL_OF_CODING_INTRA_FRAMES_DEFAULT;
  self->multislice_mode =
      GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_MODE_DEFAULT;
  self->multislice_value =
      GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_VALUE_DEFAULT;
  self->multisliceinfo_extradata_enable =
      GST_OMX_H265_VIDEO_ENC_MULTI_SLICE_INFO_EXTRADATA_DEFAULT;
}

static gboolean
gst_omx_h265_enc_flush (GstVideoEncoder * enc)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (enc);

  g_list_free_full (self->headers, (GDestroyNotify) gst_buffer_unref);
  self->headers = NULL;

  return GST_VIDEO_ENCODER_CLASS (parent_class)->flush (enc);
}

static gboolean
gst_omx_h265_enc_stop (GstVideoEncoder * enc)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (enc);

  g_list_free_full (self->headers, (GDestroyNotify) gst_buffer_unref);
  self->headers = NULL;

  return GST_VIDEO_ENCODER_CLASS (parent_class)->stop (enc);
}
static gboolean
gst_omx_h265_enc_set_format (GstOMXVideoEnc * enc, GstOMXPort * port,
    GstVideoCodecState * state)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (enc);
  GstCaps *peercaps;
  OMX_PARAM_PORTDEFINITIONTYPE port_def;
  OMX_VIDEO_PARAM_PROFILELEVELTYPE param;
  PrependSPSPPSToIDRFramesParams config_inline_header;
  QOMX_VIDEO_INTRAPERIODTYPE config_hevcintraperiod;
  OMX_VIDEO_PARAM_ERRORCORRECTIONTYPE error_corr;
  OMX_ERRORTYPE err;
  const gchar *profile_string, *level_string;

  gst_omx_port_get_port_definition (GST_OMX_VIDEO_ENC (self)->enc_out_port,
      &port_def);
  port_def.format.video.eCompressionFormat = OMX_VIDEO_CodingHEVC;
  err =
      gst_omx_port_update_port_definition (GST_OMX_VIDEO_ENC
      (self)->enc_out_port, &port_def);
  if (err != OMX_ErrorNone)
    return FALSE;

  GST_OMX_INIT_STRUCT (&param);
  param.nPortIndex = GST_OMX_VIDEO_ENC (self)->enc_out_port->index;
  err =
      gst_omx_component_get_parameter (GST_OMX_VIDEO_ENC (self)->enc,
      OMX_IndexParamVideoProfileLevelCurrent, &param);
  if (err != OMX_ErrorNone) {
    GST_WARNING_OBJECT (self,
        "Getting profile/level not supported by component");
    return TRUE;
  }


  peercaps = gst_pad_peer_query_caps (GST_VIDEO_ENCODER_SRC_PAD (enc),
  gst_pad_get_pad_template_caps (GST_VIDEO_ENCODER_SRC_PAD (enc)));
  if (peercaps) {
    GstStructure *s;

    if (gst_caps_is_empty (peercaps)) {
      gst_caps_unref (peercaps);
      GST_ERROR_OBJECT (self, "Empty caps");
      return FALSE;
    }

    s = gst_caps_get_structure (peercaps, 0);
    profile_string = gst_structure_get_string (s, "profile");
    if (profile_string) {
      if (g_str_equal (profile_string, "main")) {
        param.eProfile = OMX_VIDEO_HEVCProfileMain;
      } else {
        goto unsupported_profile;
      }
    }
    level_string = gst_structure_get_string (s, "level");
    if (level_string) {
      if (g_str_equal (level_string, "1")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel1;
      } else if (g_str_equal (level_string, "2")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel2;
      } else if (g_str_equal (level_string, "2.1")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel21;
      } else if (g_str_equal (level_string, "3")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel3;
      } else if (g_str_equal (level_string, "3.1")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel31;
      } else if (g_str_equal (level_string, "4")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel4;
      } else if (g_str_equal (level_string, "4.1")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel41;
      } else if (g_str_equal (level_string, "5")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel5;
      } else if (g_str_equal (level_string, "5.1")) {
        param.eLevel = OMX_VIDEO_HEVCMainTierLevel51;
      } else {
        goto unsupported_level;
      }
    }

    gst_caps_unref (peercaps);
  }

  err =
      gst_omx_component_set_parameter (GST_OMX_VIDEO_ENC (self)->enc,
      OMX_IndexParamVideoProfileLevelCurrent, &param);

  if (err == OMX_ErrorUnsupportedIndex) {
    GST_WARNING_OBJECT (self,
        "Setting profile/level not supported by component");
  } else if (err != OMX_ErrorNone) {
    GST_ERROR_OBJECT (self,
        "Error setting profile %u and level %u: %s (0x%08x)",
        (guint) param.eProfile, (guint) param.eLevel,
        gst_omx_error_to_string (err), err);
    return FALSE;
  }

  GST_OMX_INIT_STRUCT (&config_inline_header);

  err = gst_omx_component_get_parameter (GST_OMX_VIDEO_ENC (self)->enc,
      OMX_QcomIndexParamSequenceHeaderWithIDR, &config_inline_header);
  if (err != OMX_ErrorNone) {
    GST_ERROR_OBJECT (self,
        "can't get OMX_QcomIndexParamSequenceHeaderWithIDR %s (0x%08x)",
        gst_omx_error_to_string (err), err);
    return FALSE;
  }

  if (self->inline_sps_pps_headers) {
    config_inline_header.bEnable = OMX_TRUE;
  } else {
    config_inline_header.bEnable = OMX_FALSE;
  }

  err = gst_omx_component_set_parameter (GST_OMX_VIDEO_ENC (self)->enc,
      OMX_QcomIndexParamSequenceHeaderWithIDR, &config_inline_header);
  if (err != OMX_ErrorNone) {
      GST_ERROR_OBJECT (self,
          "can't set OMX_QcomIndexParamSequenceHeaderWithIDR %s (0x%08x)",
           gst_omx_error_to_string (err), err);
      return FALSE;
  }

  GST_OMX_INIT_STRUCT (&config_hevcintraperiod);
  config_hevcintraperiod.nPortIndex =
      GST_OMX_VIDEO_ENC (self)->enc_out_port->index;
  err = gst_omx_component_get_config (GST_OMX_VIDEO_ENC (self)->enc,
      QOMX_IndexConfigVideoIntraperiod, &config_hevcintraperiod);
  if (err != OMX_ErrorNone) {
    GST_ERROR_OBJECT (self,
        "can't get QOMX_IndexConfigVideoIntraperiod %s (0x%08x)",
        gst_omx_error_to_string (err), err);
    return FALSE;
  }

  config_hevcintraperiod.nIDRPeriod = self->periodicty_idr;
  config_hevcintraperiod.nPFrames = self->interval_intraframes;

  err = gst_omx_component_set_config (GST_OMX_VIDEO_ENC (self)->enc,
      QOMX_IndexConfigVideoIntraperiod, &config_hevcintraperiod);
  if (err != OMX_ErrorNone) {
    GST_ERROR_OBJECT (self,
        "can't set QOMX_IndexConfigVideoIntraperiod %s (0x%08x)",
        gst_omx_error_to_string (err), err);
    return FALSE;
  }

  GST_OMX_INIT_STRUCT (&error_corr);

  error_corr.nPortIndex = GST_OMX_VIDEO_ENC (self)->enc_out_port->index;

  err =
      gst_omx_component_get_parameter (GST_OMX_VIDEO_ENC (self)->enc,
      OMX_IndexParamVideoErrorCorrection, &error_corr);

  if (err != OMX_ErrorNone) {
    GST_WARNING_OBJECT (self,
        "Failed to get VideoErrorCorrection param setting");
    return TRUE;
  } else {
    // enable multi-slice
    switch (self->multislice_mode)
    {
      case GST_OMX_H265_ENC_SLICE_MODE_BITS:
        error_corr.bEnableResync = (self->multislice_value > 0) ? OMX_TRUE : OMX_FALSE;
        error_corr.nResynchMarkerSpacing = self->multislice_value;
        break;
      case GST_OMX_H265_ENC_SLICE_MODE_DISABLE:
      default:
        error_corr.bEnableResync = OMX_FALSE;
        error_corr.nResynchMarkerSpacing = 0;
        break;
    }
    err =
        gst_omx_component_set_parameter (GST_OMX_VIDEO_ENC (self)->enc,
          OMX_IndexParamVideoErrorCorrection, &error_corr);

    if (err != OMX_ErrorNone) {
      GST_ERROR_OBJECT (self,
            "Failed to set VideoErrorCorrection param setting, %s (0x%08x)",
             gst_omx_error_to_string (err), err);
      return TRUE;
    }
    if (GST_OMX_H265_ENC_SLICE_MODE_DISABLE != self->multislice_mode)
    {
       QOMX_INDEXEXTRADATATYPE extra_data;
       GST_OMX_INIT_STRUCT(&extra_data);
       extra_data.nPortIndex = GST_OMX_VIDEO_ENC (self)->enc_out_port->index;
       extra_data.nIndex = (OMX_INDEXTYPE)OMX_ExtraDataVideoEncoderSliceInfo;
       extra_data.bEnabled = OMX_TRUE;
       err = gst_omx_component_set_parameter(GST_OMX_VIDEO_ENC (self)->enc,
                          OMX_QcomIndexParamIndexExtraDataType,
                          &extra_data);
       if (err != OMX_ErrorNone)
       {
          GST_ERROR_OBJECT (self,
               "Failed to set OMX_QcomIndexParamIndexExtraDataType param setting, %s (0x%08x)",
               gst_omx_error_to_string (err), err);
          return FALSE;
       }
       GST_DEBUG_OBJECT (self, "OMX_ExtraDataVideoEncoderSliceInfo enabled" );
    }
  }
  return TRUE;

unsupported_profile:
  GST_ERROR_OBJECT (self, "Unsupported profile %s", profile_string);

  return FALSE;

unsupported_level:
  GST_ERROR_OBJECT (self, "Unsupported level %s", level_string);

  return FALSE;
}

static GstCaps *
gst_omx_h265_enc_get_caps (GstOMXVideoEnc * enc, GstOMXPort * port,
    GstVideoCodecState * state)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (enc);
  GstCaps *caps;
  OMX_ERRORTYPE err;
  OMX_VIDEO_PARAM_PROFILELEVELTYPE param;
  const gchar *profile, *level;

  caps = gst_caps_new_simple ("video/x-h265",
      "stream-format", G_TYPE_STRING, "byte-stream",
      "alignment", G_TYPE_STRING, "au", NULL);

  GST_OMX_INIT_STRUCT (&param);
  param.nPortIndex = GST_OMX_VIDEO_ENC (self)->enc_out_port->index;

  err =
      gst_omx_component_get_parameter (GST_OMX_VIDEO_ENC (self)->enc,
      OMX_IndexParamVideoProfileLevelCurrent, &param);
  if (err != OMX_ErrorNone && err != OMX_ErrorUnsupportedIndex) {
    gst_caps_unref (caps);
    return NULL;
  }

  if (err == OMX_ErrorNone) {
    switch (param.eProfile) {
      case OMX_VIDEO_HEVCProfileMain:
        profile = "main";
        break;
      default:
        g_assert_not_reached ();
        return NULL;
    }

    switch (param.eLevel) {
      case OMX_VIDEO_HEVCMainTierLevel1:
        level = "1";
        break;
      case OMX_VIDEO_HEVCMainTierLevel2:
        level = "2";
        break;
      case OMX_VIDEO_HEVCMainTierLevel21:
        level = "2.1";
        break;
      case OMX_VIDEO_HEVCMainTierLevel3:
        level = "3";
        break;
      case OMX_VIDEO_HEVCMainTierLevel31:
        level = "3.1";
        break;
      case OMX_VIDEO_HEVCMainTierLevel4:
        level = "4";
        break;
      case OMX_VIDEO_HEVCMainTierLevel41:
        level = "4.1";
        break;
      case OMX_VIDEO_HEVCMainTierLevel5:
        level = "5";
        break;
      case OMX_VIDEO_HEVCMainTierLevel51:
        level = "5.1";
        break;        
      default:
        g_assert_not_reached ();
        return NULL;
    }

    gst_caps_set_simple (caps,
        "profile", G_TYPE_UINT, profile, "level", G_TYPE_UINT, level, NULL);
  }

  return caps;
}
static GstFlowReturn
gst_omx_h265_enc_handle_output_frame (GstOMXVideoEnc * enc, GstOMXPort * port,
    GstOMXBuffer * buf, GstVideoCodecFrame * frame)
{
  GstOMXH265Enc *self = GST_OMX_H265_ENC (enc);
  GST_DEBUG_OBJECT (self, "buf->omx_buf->nFlags = 0x%x",buf->omx_buf->nFlags);
  if (buf->omx_buf->nFlags & OMX_BUFFERFLAG_CODECCONFIG) {
    /* The codec data is /VPS/SPS/PPS with a startcode => bytestream stream format
     * For bytestream stream format the VPS/SPS/PPS is only in-stream and not
     * in the caps!
     */
    if (buf->omx_buf->nFilledLen >= 4 &&
        GST_READ_UINT32_BE (buf->omx_buf->pBuffer +
            buf->omx_buf->nOffset) == 0x00000001) {
      GstBuffer *hdrs;
      GstMapInfo map = GST_MAP_INFO_INIT;

      GST_DEBUG_OBJECT (self, "got codecconfig in byte-stream format");

      hdrs = gst_buffer_new_and_alloc (buf->omx_buf->nFilledLen);

      gst_buffer_map (hdrs, &map, GST_MAP_WRITE);
      memcpy (map.data,
          buf->omx_buf->pBuffer + buf->omx_buf->nOffset,
          buf->omx_buf->nFilledLen);
      gst_buffer_unmap (hdrs, &map);
      self->headers = g_list_append (self->headers, hdrs);

      if (frame)
        gst_video_codec_frame_unref (frame);

      return GST_FLOW_OK;
    }
  } else if (self->headers) {
    gst_video_encoder_set_headers (GST_VIDEO_ENCODER (self), self->headers);
    self->headers = NULL;
  }

  return
      GST_OMX_VIDEO_ENC_CLASS
      (gst_omx_h265_enc_parent_class)->handle_output_frame (enc, port, buf,
      frame);
}
