# Git workflow

- Continue on the current topic branch for related work. Create a descriptively named branch for a distinct task when it would keep the work easier to review or avoid mixing it with an unrelated change.
- Commit task-related changes in logical groups with descriptive messages. For larger tasks, commit at meaningful checkpoints. Review what is staged and preserve unrelated changes already in the working tree or index.
- Before the final response to a turn that changes the repository, run the relevant checks, commit the completed work, and push the task branch to `origin` (the GitHub fork). Set the branch's tracking upstream on its first push. Read-only turns can skip committing and pushing.
- Report the branch, commit, verification results, and push status in the final response. If the push is blocked, keep the local commit and report the specific blocker.
