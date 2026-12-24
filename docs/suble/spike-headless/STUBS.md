> Superseded by HOSTCONTEXT.md, which is based on the compile results from CI. The member list below came from an early grep.

# Context members used by the automation host (from grep, UNVERIFIED by compile)

Counts are occurrences in `auto4_lua.cpp`, `auto4_base.cpp`, `auto4_lua_assfile.cpp`, `ass_file.cpp`.

Keep (real implementation):
- `ass->Properties`, `ass->Events`, `ass->Styles`, `ass->Info` (AssFile itself)
- `path->MakeAbsolute`, `path->MakeRelative`, `path->Decode`
- `subsController->Filename`, `subsController->AddFileOpenListener`
- `selectionController->GetActiveLine`, `GetSelectedSet`, `SetSelectionAndActive`

Stub (return nil/empty/0, as Aegisub already does without video):
- `project->VideoProvider` (5), `project->Timecodes` (2), `project->Keyframes` (1)
- `videoController->TimeAtFrame`, `FrameAtTime`, `GetAspectRatioValue`, `GetAspectRatioType`
- `audioController->GetTimingController` (2), plain `audioController`

Drop or abstract (GUI):
- `frame->StatusTimeout`, `frame`, `parent`

Proposed interface:

```cpp
struct HostContext {
    virtual ~HostContext() = default;
    virtual AssFile& Ass() = 0;
    virtual agi::Path& Paths() = 0;
    virtual std::string Filename() const = 0;
    virtual int ActiveLine() const = 0;                 // index or -1
    virtual std::vector<int> SelectedLines() const = 0;
    virtual void SetSelection(std::vector<int>, int active) = 0;
    virtual std::optional<std::pair<int,int>> VideoSize() const { return {}; }
    virtual void Status(const std::string&, int ms) {}  // no-op in CLI
};
```
`ass_file.cpp::GetEffectiveLayoutResolution` should take sizes as parameters instead of reaching `project->VideoProvider()`.
