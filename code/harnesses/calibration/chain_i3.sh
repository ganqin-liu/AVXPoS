#!/usr/bin/env bash
cd $WORK/exp3
bash build_exp3.sh > build_exp3.out 2>&1 && grep -q "BUILD EXP3 DONE" build_exp3.out && bash run_exp3.sh calib,policy > run_exp3.out 2>&1
