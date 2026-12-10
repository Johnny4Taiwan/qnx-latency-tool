#!/bin/sh
# Headless install of QNX SDP 8.0 on this VM (Stage 2, 2026-12-11).
#
# Prerequisites — done by a browser task with the saved myQNX login:
#   1. qnx-setup-2.0.4-202501021438-linux.run in qnx-install/
#      (downloaded from https://www.qnx.com/download/group.html?programid=29178
#      using the myQNX account hcl1023@yahoo.com.tw; a direct curl
#      download is NOT possible — the link redirects to the myQNX
#      login page, and the download is only allowed once the licence
#      is deployed to the account.)
#   2. The licence is already Accepted + Deployed in myQNX
#      (QNX SDP 8.0 Perpetual Developer License, Non-Commercial
#      Single-User, serial 911285-10514925).
#
# Credentials are NOT stored in this script or in the repo. The
# Software Center command-line client needs the myQNX login on its
# command line, so pass them as environment variables:
#   QNX_USER       myQNX login, e.g. hcl1023@yahoo.com.tw
#   QNX_PASSWORD   myQNX password (prompted for if unset)
# -activateAll is used instead of -addLicenseKey because only one
# licence is deployed to the account (per the QNX Software Center
# User's Guide, -activateAll activates all keys that need it).
#
# The .run installer itself is interactive: it shows the QNX licence
# agreement and asks you to accept it. Run this script from a terminal
# where you can answer that prompt.
#
# What it installs: QNX Software Center into ~/qnx, then QNX SDP 8.0
# (baseline com.qnx.qnx800) into ~/qnx800 — about 6.4 GB installed.
# The Quick Start QEMU image package is deliberately NOT installed:
# it unpacks to a 47 GB disk file and this project boots its own
# small mkifs image instead (see qnx/buildfile).
#
# Usage:
#   ./qnx-install/install-sdp.sh [path/to/qnx-setup-*-linux.run]
set -eu

RUN="${1:-qnx-install/qnx-setup-2.0.4-202501021438-linux.run}"
if [ ! -f "$RUN" ]; then
    echo "install-sdp: installer not found: $RUN" >&2
    echo "Download it first (browser task, myQNX login required):" >&2
    echo "  https://www.qnx.com/download/group.html?programid=29178" >&2
    exit 1
fi

# The .run file must be a real Makeself archive, not the myQNX login
# page (a direct curl download returns an HTML login page instead).
if file "$RUN" | grep -qi html; then
    echo "install-sdp: $RUN looks like an HTML page, not the installer." >&2
    echo "It was probably downloaded without a myQNX login." >&2
    echo "Re-download it with the browser task (myQNX login required)." >&2
    exit 1
fi

if [ -z "${QNX_USER:-}" ]; then
    printf 'myQNX user: '
    read -r QNX_USER
fi
if [ -z "${QNX_PASSWORD:-}" ]; then
    printf 'myQNX password: '
    stty -echo
    read -r QNX_PASSWORD
    stty echo
    echo
fi

# Install the QNX Software Center (interactive: licence agreement).
bash "$RUN"

C="$HOME/qnx/qnxsoftwarecenter/qnxsoftwarecenter_clt"
if [ ! -x "$C" ]; then
    echo "install-sdp: Software Center CLI not found at $C" >&2
    exit 1
fi

# Retry loop: the Java-based client can fail spuriously; retry each step.
retry() {
    i=1
    while [ "$i" -le 5 ]; do
        if "$@"; then
            return 0
        fi
        echo "install-sdp: attempt $i failed, retrying: $*" >&2
        i=$((i + 1))
        sleep 5
    done
    echo "install-sdp: FAILED after 5 attempts: $*" >&2
    return 1
}

retry "$C" -myqnx.user "$QNX_USER" -myqnx.password "$QNX_PASSWORD" \
    -activateAll
retry "$C" -myqnx.user "$QNX_USER" -myqnx.password "$QNX_PASSWORD" \
    -mirrorBaseline qnx800
retry "$C" -myqnx.user "$QNX_USER" -myqnx.password "$QNX_PASSWORD" \
    -cleanInstall -installBaseline com.qnx.qnx800 -destination "$HOME/qnx800"

echo "install-sdp: QNX SDP 8.0 installed in $HOME/qnx800"
echo "Verify with: source ~/qnx800/qnxsdp-env.sh && qcc -V"
