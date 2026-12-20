#!/usr/bin/env bash
# Test the website: the installer's JavaScript (at least 95% line coverage of site/js,
# without the page wiring in app.js and ui.js) and the links
# between the pages. Needs Node 22+ and Python 3.
set -euo pipefail
cd "$(dirname "$0")/.."

python3 tools/site.py --check
exec node --test \
  --experimental-test-coverage \
  --test-coverage-include='site/js/**' \
  --test-coverage-exclude='site/js/app.js' \
  --test-coverage-exclude='site/js/ui.js' \
  --test-coverage-lines=95 \
  'site/test/*.test.js'
