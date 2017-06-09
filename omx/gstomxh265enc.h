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

#ifndef __GST_OMX_H265_ENC_H__
#define __GST_OMX_H265_ENC_H__

#include <gst/gst.h>
#include "gstomxvideoenc.h"

G_BEGIN_DECLS

#define GST_TYPE_OMX_H265_ENC \
  (gst_omx_h265_enc_get_type())
#define GST_OMX_H265_ENC(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST((obj),GST_TYPE_OMX_H265_ENC,GstOMXH265Enc))
#define GST_OMX_H265_ENC_CLASS(klass) \
  (G_TYPE_CHECK_CLASS_CAST((klass),GST_TYPE_OMX_H265_ENC,GstOMXH265EncClass))
#define GST_OMX_H265_ENC_GET_CLASS(obj) \
  (G_TYPE_INSTANCE_GET_CLASS((obj),GST_TYPE_OMX_H265_ENC,GstOMXH265EncClass))
#define GST_IS_OMX_H265_ENC(obj) \
  (G_TYPE_CHECK_INSTANCE_TYPE((obj),GST_TYPE_OMX_H265_ENC))
#define GST_IS_OMX_H265_ENC_CLASS(obj) \
  (G_TYPE_CHECK_CLASS_TYPE((klass),GST_TYPE_OMX_H265_ENC))

typedef struct _GstOMXH265Enc GstOMXH265Enc;
typedef struct _GstOMXH265EncClass GstOMXH265EncClass;

typedef enum _GstOMXH265EncSliceMode
{
  GST_OMX_H265_ENC_SLICE_MODE_DISABLE = 0,
  GST_OMX_H265_ENC_SLICE_MODE_BITS = 3
}GstOMXH265EncSliceMode;

struct _GstOMXH265Enc
{
  GstOMXVideoEnc parent;
  guint32 interval_intraframes;
  gboolean inline_sps_pps_headers;
  guint32 periodicty_idr;
  GstOMXH265EncSliceMode multislice_mode;
  guint32 multislice_value;
  gboolean multisliceinfo_extradata_enable;
  GList *headers;
};

struct _GstOMXH265EncClass
{
  GstOMXVideoEncClass parent_class;
};

GType gst_omx_h265_enc_get_type (void);

G_END_DECLS

#endif /* __GST_OMX_H265_ENC_H__ */

