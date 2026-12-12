#!/bin/bash
# add-frontmatter.sh — Add frontmatter to CHG files

CHG_DIR="docs/changes"

for file in "$CHG_DIR"/CHG-*.md; do
  # Check if frontmatter already exists
  if head -1 "$file" | grep -q "^---"; then
    continue
  fi
  
  # Extract CHG number and title
  filename=$(basename "$file" .md)
  chg_num=$(echo "$filename" | grep -o "CHG-[0-9]*")
  title=$(echo "$filename" | sed "s/CHG-[0-9]*-//" | tr "-" " ")
  
  # Extract created date
  created=$(grep -m1 "Created" "$file" | awk '{print $NF}')
  
  # Extract area from title (basic heuristic)
  area="project"
  if echo "$title" | grep -qi "ci\|build\|test"; then
    area="build"
  elif echo "$title" | grep -qi "ui\|menu\|screen"; then
    area="ui"
  elif echo "$title" | grep -qi "card\|joker\|score"; then
    area="gameplay"
  elif echo "$title" | grep -qi "draw\|render\|sprite"; then
    area="graphics"
  elif echo "$title" | grep -qi "fps\|perf\|memory"; then
    area="perf"
  fi
  
  # Create frontmatter
  frontmatter="---
type: change
status: archived
area: $area
tags: [chg, $(echo "$title" | tr " " "," | tr "[:upper:]" "[:lower:]")]
created: $created
---

"
  
  # Add frontmatter to file
  echo "$frontmatter$(cat "$file")" > "$file"
  echo "Added frontmatter to $filename"
done

echo "Done!"
