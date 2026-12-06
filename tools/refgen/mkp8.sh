#!/bin/bash
# phase 8 references: setParameter / getParameter / display sweeps and renders with parameter overrides
cd ~/re/oatmeal
B=/home/mridlen/Dropbox/Apps/Fuzzpilz_Oatmeal_VSTi_All-In-One_Pack/oatmealprs.dat
./oat.sh setdiff - 0 ref/p8/setdiff_init.txt; ./oat.sh setdiff $B 7 ref/p8/setdiff_fac7.txt; ./oat.sh setdiff $B 33 ref/p8/setdiff_fac33.txt
./oat.sh sweep - 0 1001 ref/p8/sweep_init.tsv
P=ref/p5/reverb/angles0; R=ref/p8/render
while read -r name ov; do
  [ -z "$name" ] && continue
  echo "$ov" > $R/$name.args
  OAT_BPM=120 OAT_RAND=1 ./oat.sh render $P.omp 0 $P.evt $R/$name.wav 44100 1 $ov >/dev/null 2>&1
done <<'LIST'
osc 0=0.2 2=0.6 13=0.55 3=0.3 4=0.4 5=0.7
env 60=0.2 61=0.3 62=0.5 63=0.6 64=0.4 65=0.3 66=0.3
filter 41=0.4 42=0.7 43=0.6 44=0.3 45=0.2 47=0.4 48=0.5
penv 164=1 165=0.4 166=0.3 179=0.3 167=0.7 169=0.6 170=0.3
penv_oct 164=1 179=0.3
mix 0=0.2 2=0.6 13=0.55 60=0.2 63=0.6 66=0.3 107=0.6 164=1 165=0.4 166=0.3 179=0.3 41=0.4 42=0.7 21=0.3 167=0.7 169=0.6 170=0.3
fx 67=0.5 69=0.3 74=0.5 75=1 80=0.3 82=0.7 89=0.6 216=0.5 217=0.3
LIST
