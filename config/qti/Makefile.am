EXTRA_DIST = gstomx.conf

if USE_OMX_TARGET_QTI
configdir = $(sysconfdir)/xdg
if TARGET_VPU554
if TARGET_VPU554_VIDEO_6155
config_DATA = gstomx.conf
else
config_DATA = vpu554/gstomx.conf
endif
else
config_DATA = gstomx.conf
endif
endif

