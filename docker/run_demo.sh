#!/bin/bash
# Headless demo of BAD / HashSIFT (RA-L 2021).
#  1. docker/headless_demo: both upstream demos (planar homography, EuRoC fundamental matrix)
#     with BAD, HashSIFT and ORB; prints inlier tables and "[demo] RESULT: PASS|FAIL".
#  2. The unmodified upstream homography_demo under Xvfb (it ends in cv::waitKey(), so it runs under
#     "timeout 20" and is stopped after it has printed its statistics).
set -u
cd /opt/efficient-descriptors/build || exit 1

if [ "${SKIP_UPSTREAM:-0}" != "1" ]; then
  echo "[demo] upstream ./homography_demo (BAD512) under Xvfb:"
  xvfb-run -a timeout 20 ./homography_demo 2>&1 | grep -v '^$'
  echo "[demo] upstream ./homography_demo hashsift under Xvfb:"
  xvfb-run -a timeout 20 ./homography_demo hashsift 2>&1 | grep -v '^$'
fi

./headless_demo imgs "$@"
