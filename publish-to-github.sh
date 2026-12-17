#!/usr/bin/env bash
# Publishes WindowsCE2Discord to GitHub.
#
# Usage:
#   bash publish-to-github.sh [path-to-project-folder]
#
# Prerequisites: git, and either the GitHub CLI (gh) or a repo you created
# at https://github.com/new
set -e

PROJECT_DIR="${1:-WindowsCE2Discord}"
REPO_NAME="WindowsCE2Discord"

if [ ! -d "$PROJECT_DIR" ]; then
  echo "Error: folder '$PROJECT_DIR' not found. Unzip WindowsCE2Discord.zip first." >&2
  exit 1
fi

cd "$PROJECT_DIR"

# 1. Make sure it's a git repo with an initial commit
if [ ! -d .git ]; then
  echo "Initializing git repo..."
  git init -b main 2>/dev/null || git init
  git add -A
  git commit -m "Initial commit: Discord client for Windows CE 6.0"
fi

# 2. Publish
if command -v gh >/dev/null 2>&1; then
  echo "Using GitHub CLI..."
  gh auth status >/dev/null 2>&1 || gh auth login
  if gh repo view "$REPO_NAME" >/dev/null 2>&1; then
    echo "Repo '$REPO_NAME' already exists - pushing..."
    git remote remove origin 2>/dev/null || true
    git remote add origin "https://github.com/$(gh api user --jq .login)/$REPO_NAME.git"
    git push -u origin main
  else
    gh repo create "$REPO_NAME" --public --source=. --push
  fi
else
  echo "GitHub CLI (gh) not found. Install it from https://cli.github.com/ then re-run this script."
  echo "Or create the repo manually at https://github.com/new (name: $REPO_NAME, no README), then run:"
  echo "  git remote add origin https://github.com/<your-username>/$REPO_NAME.git"
  echo "  git push -u origin main"
fi

echo "Done! Your repo should be live at https://github.com/<your-username>/$REPO_NAME"
