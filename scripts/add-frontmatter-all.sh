#!/bin/bash
# add-frontmatter-all.sh — Add frontmatter to docs without it

DOCS_DIR="docs"

find "$DOCS_DIR" -name "*.md" -exec sh -c '
  file="$1"
  
  # Check if frontmatter already exists
  if head -1 "$file" | grep -q "^---"; then
    exit 0
  fi
  
  # Extract filename without path and extension
  filename=$(basename "$file" .md)
  relpath=$(echo "$file" | sed "s|^$DOCS_DIR/||")
  
  # Determine type based on path
  type="doc"
  if echo "$relpath" | grep -q "^changes/"; then
    type="change"
  elif echo "$relpath" | grep -q "^audit/"; then
    type="audit"
  elif echo "$relpath" | grep -q "^pipeline/"; then
    type="verdict"
  elif echo "$relpath" | grep -q "^roadmaps/"; then
    type="roadmap"
  elif echo "$relpath" | grep -q "^plans/"; then
    type="plan"
  elif echo "$relpath" | grep -q "^design/specs/"; then
    type="spec"
  elif echo "$relpath" | grep -q "^design/"; then
    type="design"
  fi
  
  # Determine status
  status="done"
  if echo "$relpath" | grep -q "^archive/"; then
    status="deprecated"
  elif echo "$relpath" | grep -q "^pipeline/"; then
    status="archived"
  elif echo "$relpath" | grep -q "^roadmaps/"; then
    status="archived"
  elif echo "$relpath" | grep -q "^plans/"; then
    status="proposed"
  fi
  
  # Determine area based on path/content
  area="project"
  if echo "$relpath" | grep -q "^design/\|^architecture/"; then
    area="ui"
  elif echo "$relpath" | grep -q "^qa/\|^testing/"; then
    area="build"
  elif echo "$relpath" | grep -q "^audit/"; then
    area="project"
  elif echo "$relpath" | grep -q "^pipeline/"; then
    area="project"
  fi
  
  # Generate tags from filename
  tags=$(echo "$filename" | tr "[:upper:]" "[:lower:]" | tr "-" ",")
  
  # Create frontmatter
  frontmatter="---
type: $type
status: $status
area: $area
tags: [$tags]
---

"
  
  # Add frontmatter to file
  echo "$frontmatter$(cat "$file")" > "$file"
  echo "Added frontmatter to $relpath"
' _ {} \;

echo "Done!"
