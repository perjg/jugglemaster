#!/bin/sh
# Condenses xcodebuild output to diagnostics from this repo, compiler crashes, test results and the final status.
grep -E '^/[^ ]+:[0-9]+:[0-9]+: (error|warning)|^(Test|Suite) .*(passed|failed|recorded an issue)|✘|^\*\* .* \*\*|^Testing failed|error: |^Please submit a bug report|^[0-9]+\.[[:space:]]|^ for .* \(at /' \
  | grep -v -E '/jmlib/.*warning:|appintentsmetadataprocessor|^[0-9]+\.[[:space:]]Program arguments' \
  | awk '!seen[$0]++'
