#!/bin/bash
# add-see-also.sh — Add See Also sections to docs without them

DOCS_DIR="docs"

find "$DOCS_DIR" -name "*.md" -exec sh -c '
  file="$1"
  
  # Check if See Also already exists
  if grep -q "## See Also" "$file"; then
    exit 0
  fi
  
  # Get relative path
  relpath=$(echo "$file" | sed "s|^$DOCS_DIR/||")
  
  # Determine related docs based on path
  see_also=""
  
  if echo "$relpath" | grep -q "^design/specs/"; then
    see_also="- [[docs/design/component-library|Component Library]]\n- [[docs/design/visual-style-guide|Visual Style Guide]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^design/"; then
    see_also="- [[docs/design/specs/_template|Spec Template]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^testing/"; then
    see_also="- [[docs/testing/ppsspp|PPSSPP Testing]]\n- [[docs/testing/automation|Automation Guide]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^pspsdk/"; then
    see_also="- [[docs/pspsdk/README|PSP SDK Reference]]\n- [[docs/pspsdk/memory|Memory Model]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^performance/"; then
    see_also="- [[docs/performance/profiling|Performance Profiling]]\n- [[docs/testing/ppsspp|PPSSPP Testing]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^project/"; then
    see_also="- [[docs/project/WORKFLOWS|Workflows]]\n- [[docs/project/GIT_WORKFLOW|Git Workflow]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^architecture/"; then
    see_also="- [[docs/ARCHITECTURE|Architecture]]\n- [[docs/architecture/game-systems|Game Systems]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^audit/"; then
    see_also="- [[docs/README|Documentation Map]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^changes/"; then
    see_also="- [[docs/README|Documentation Map]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^pipeline/"; then
    see_also="- [[docs/README|Documentation Map]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^roadmaps/"; then
    see_also="- [[docs/README|Documentation Map]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^plans/"; then
    see_also="- [[docs/README|Documentation Map]]\n- [[HOME|Back to Home]]"
  elif echo "$relpath" | grep -q "^qa/"; then
    see_also="- [[docs/testing/ppsspp|PPSSPP Testing]]\n- [[docs/testing/automation|Automation Guide]]\n- [[HOME|Back to Home]]"
  else
    see_also="- [[docs/README|Documentation Map]]\n- [[HOME|Back to Home]]"
  fi
  
  # Add See Also section
  echo -e "\n## See Also\n\n$see_also" >> "$file"
  echo "Added See Also to $relpath"
' _ {} \;

echo "Done!"
