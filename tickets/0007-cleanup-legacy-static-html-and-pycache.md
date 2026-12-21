# Clean Up Legacy Static HTML and Untracked Pycache

## Summary
Remove obsolete `examples/*/index.html` artifacts from earlier static deploys (now superseded by `wiki/`) and ignore/remove `scripts/__pycache__/`.

## Requirements
- Audit and remove stale `examples/*/index.html` files that are no longer used now that MkDocs builds everything into `wiki/`.
- Add `__pycache__/` and `*.pyc` to `.gitignore` if missing, and delete `scripts/__pycache__/`.
- Confirm all links in `wiki/` and root `index.html` redirect continue working.

## Verification & Acceptance Criteria
- [ ] `git status` is completely clean with no untracked `__pycache__/` files.
- [ ] No broken links in `wiki/` or root `index.html`.
- [ ] All 109 `.jbo` examples and CTest suites still pass.

---
<!-- Questions and clarifications log -->
