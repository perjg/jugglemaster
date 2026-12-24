#!/bin/bash

# Deploy script for JuggleMaster WebAssembly UI to Dreamhost
# Requires environment variables: DREAMHOST_HOST, DREAMHOST_USER
# Requires SSH keys to be set up (see DREAMHOST_SSH_SETUP.md)

set -e  # Exit on error

# Check required environment variables
if [ -z "$DREAMHOST_HOST" ] || [ -z "$DREAMHOST_USER" ]; then
  echo "Error: Required environment variables not set:"
  echo "  DREAMHOST_HOST: ${DREAMHOST_HOST:-not set}"
  echo "  DREAMHOST_USER: ${DREAMHOST_USER:-not set}"
  exit 1
fi

# Get the directory where this script is located
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

echo "Building JuggleMaster UI..."
npm run build

if [ ! -d "dist" ]; then
  echo "Error: dist directory not found after build"
  exit 1
fi

echo "Deploying to Dreamhost..."
echo "  Host: $DREAMHOST_HOST"
echo "  User: $DREAMHOST_USER"
echo "  Destination: jugglemaster.net/"

# Deploy using rsync with SSH keys
rsync -avz --delete --chmod=D755,F644 \
  --exclude='.DS_Store' \
  --exclude='*.map' \
  dist/ \
  "$DREAMHOST_USER@$DREAMHOST_HOST:~/jugglemaster.net/"

echo "Deployment complete!"
