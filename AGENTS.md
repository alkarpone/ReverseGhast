# ReverseGhast agent instructions

- Use Graphify first for codebase exploration. Compare its reported commit
  with the checkout before relying on relationships. Use the actual source
  to verify implementations and any differences from the graph.
- Ask the user for the release version before each new versioned build unless
  they have already supplied it for that build. Deploy Windows VST3 bundles to
  `C:/Program Files/Common Files/VST3/ReverseGhast/` using the versioned
  product name and plug-in code. Preserve other versions.
- Prefer targeted source reads for the files and symbols in scope. Avoid
  repeated full-project scans and use text search for literals or unindexed
  code.
- Preserve working DSP behavior, parameter meaning, precision and processing
  order unless the task specifically changes them. Treat legacy BassMutator
  processors as reusable source that was outside the active PhaseScar chain.
- Follow real-time audio requirements. Preallocate working buffers before
  audio processing. Keep audio callbacks free of allocation, locks, I/O and
  GUI calls. Move analysis and UI work to a consumer thread.
- Configure and build the relevant plugin targets and run CTest for DSP and
  processor changes. Record which platform, format and host checks ran.
- Keep README, architecture and migration documentation synchronized when
  the build, state format, dependency boundaries or component behavior changes.
- Keep ReverseGhast independent of the PhaseScar source directory. Use a
  shared external JUCE checkout and leave the original PhaseScar project
  untouched.
  - Use the ReverseGhast Graphify repository by default.
- If Graphify MCP tools are unavailable, explicitly report this before
  falling back to conventional codebase exploration.
- After significant source code changes, refresh the ReverseGhast
  Graphify index if supported and verify its indexed commit.
- After completing each implementation phase, run the relevant checks,
  update the checkpoint and documentation, commit the phase and push it to
  the tracked branch on GitHub. The push triggers Graphify indexing. Compare
  the indexed SHA with the pushed commit and record the verification result.
