#!/usr/bin/env bash
# round 192c: growkwin192c.sh under openbox: a window at the lower edge came up 1 px higher once with every core busy. In the published 0.1.35.1 too?
WM=openbox EDGE_OPENS="${EDGE_OPENS:-12}" BUSY="${BUSY:-4}" exec bash "$(dirname "$0")/growkwin192c.sh"
