#!/bin/bash
# stuckplug192b.sh <JUCE's juce_audio_processors/format_types/LV2_SDK/lv2> <folder for LV2 bundles>: builds "Never Returns.lv2" there
set -e
here=$(cd "$(dirname "$0")" && pwd)
b="$2/Never Returns.lv2"
mkdir -p "$b"
gcc -O2 -fPIC -shared -fvisibility=hidden -I "$1" "$here/stuckplug192b.c" -o "$b/stuck.so"
cat > "$b/manifest.ttl" <<X
@prefix lv2: <http://lv2plug.in/ns/lv2core#> .
@prefix rdfs: <http://www.w3.org/2000/01/rdf-schema#> .
<urn:lynx:test:stuck192b> a lv2:Plugin ; lv2:binary <stuck.so> ; rdfs:seeAlso <stuck.ttl> .
X
{
cat <<X
@prefix lv2: <http://lv2plug.in/ns/lv2core#> .
@prefix doap: <http://usefulinc.com/ns/doap#> .
<urn:lynx:test:stuck192b> a lv2:Plugin , lv2:AmplifierPlugin ; doap:name "Never Returns" ; lv2:minorVersion 1 ; lv2:microVersion 0 ;
X
i=0
for p in "InputPort in_l In_L" "InputPort in_r In_R" "OutputPort out_l Out_L" "OutputPort out_r Out_R"; do
  set -- $p
  echo "  lv2:port [ a lv2:AudioPort , lv2:$1 ; lv2:index $i ; lv2:symbol \"$2\" ; lv2:name \"$3\" ] ;"
  i=$((i + 1))
done
echo '  lv2:port [ a lv2:ControlPort , lv2:InputPort ; lv2:index 4 ; lv2:symbol "gain" ; lv2:name "Gain" ; lv2:default 1.0 ; lv2:minimum 0.0 ; lv2:maximum 2.0 ] .'
} > "$b/stuck.ttl"
