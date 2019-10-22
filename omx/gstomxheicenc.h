/* Copyright (c) 2016-2017, 2019 The Linux Foundation. All rights reserved.
 *
 * Copyright (C) 2011, Hewlett-Packard Development Company, L.P.
 * Author: Sebastian Dröge <sebastian.droege@collabora.co.uk>, Collabora Ltd.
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
 */

#ifndef __GST_OMX_HEIC_ENC_H__
#define __GST_OMX_HEIC_ENC_H__

#include <gst/gst.h>
#include "gstomxvideoenc.h"

G_BEGIN_DECLS

#define GST_TYPE_OMX_HEIC_ENC \
  (gst_omx_heic_enc_get_type())
#define GST_OMX_HEIC_ENC(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST((obj),GST_TYPE_OMX_HEIC_ENC,GstOMXHEICEnc))
#define GST_OMX_HEIC_ENC_CLASS(klass) \
  (G_TYPE_CHECK_CLASS_CAST((klass),GST_TYPE_OMX_HEIC_ENC,GstOMXHEICEncClass))
#define GST_OMX_HEIC_ENC_GET_CLASS(obj) \
  (G_TYPE_INSTANCE_GET_CLASS((obj),GST_TYPE_OMX_HEIC_ENC,GstOMXHEICEncClass))
#define GST_IS_OMX_HEIC_ENC(obj) \
  (G_TYPE_CHECK_INSTANCE_TYPE((obj),GST_TYPE_OMX_HEIC_ENC))
#define GST_IS_OMX_HEIC_ENC_CLASS(obj) \
  (G_TYPE_CHECK_CLASS_TYPE((klass),GST_TYPE_OMX_HEIC_ENC))

typedef struct _GstOMXHEICEnc GstOMXHEICEnc;
typedef struct _GstOMXHEICEncClass GstOMXHEICEncClass;

typedef enum _GstOMXHEICEncSliceMode
{
  GST_OMX_HEIC_ENC_SLICE_MODE_DISABLE = 0,
  GST_OMX_HEIC_ENC_SLICE_MODE_BITS = 3
}GstOMXHEICEncSliceMode;

struct _GstOMXHEICEnc
{
  GstOMXVideoEnc parent;
  GList *headers;
};

struct _GstOMXHEICEncClass
{
  GstOMXVideoEncClass parent_class;
};

GType gst_omx_heic_enc_get_type (void);

G_END_DECLS

#endif /* __GST_OMX_HEIC_ENC_H__ */

