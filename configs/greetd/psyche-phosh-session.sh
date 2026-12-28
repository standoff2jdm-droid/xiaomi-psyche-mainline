#!/bin/sh
export GDK_BACKEND=wayland
export XDG_CURRENT_DESKTOP=Phosh:GNOME
export XDG_SESSION_TYPE=wayland
export XDG_SESSION_DESKTOP=phosh
export WLR_BACKENDS=drm,libinput
export WLR_NO_HARDWARE_CURSORS=1
export WLR_LIBINPUT_NO_DEVICES=1

if ls /sys/class/drm/card*-DSI-* >/dev/null 2>&1; then
  MSM_CARD=$(readlink -f /dev/dri/by-path/platform-ae01000.display-controller-card 2>/dev/null || echo /dev/dri/card1)
  export WLR_DRM_DEVICES="$MSM_CARD"
  export WLR_RENDERER=gles2
  export GSK_RENDERER=gl
elif [ -e /dev/dri/renderD128 ]; then
  export WLR_RENDERER=gles2
  export WLR_RENDER_DRM_DEVICE=/dev/dri/renderD128
  export GSK_RENDERER=gl
else
  export WLR_RENDERER=pixman
  export LIBGL_ALWAYS_SOFTWARE=1
  export MESA_LOADER_DRIVER_OVERRIDE=llvmpipe
  export GSK_RENDERER=cairo
fi

# Ensure visible backlight level after Phosh initializes DSI0
(sleep 4; echo 2000 > /sys/class/backlight/ae94000.dsi.0/brightness 2>/dev/null || true) &

exec /usr/bin/phosh-session
