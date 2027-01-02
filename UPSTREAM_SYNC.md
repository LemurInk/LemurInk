# Upstream synchronization

The original SHA-1 history starts from the official CrossPoint Reader develop tree at [52389085](https://github.com/crosspoint-reader/crosspoint-reader/commit/5238908583822fe80ecbd7dac8ee879331f6d600), 57 commits after the 2.1.0 tag. This baseline includes the A4 device profile and current rendering changes. The SDK is pinned to 4aee76c9 and Dessen to ab09b607. The native simulator is pinned separately in simulator/macos.ini.

- `origin` is `git@github.com:LemurInk/LemurInk.git`.
- `upstream` is `https://github.com/crosspoint-reader/crosspoint-reader.git`.

After a new clone add the upstream remote if absent and initialize submodules recursively. Use SHA-1 for compatibility. Run `make upstream-check` to fetch develop without merging. The first pair counts commits unique to the catalog baseline and the fetched head. The next lines show incoming commits and tag references. The scheduled job only reports.

Review candidate changes on a feature branch off develop. Check HAL signatures, third-party notices, partition tables, flags, generated strings and the simulator API. Keep PocketInk OTA limited to the catalog's scoped public/private policy and the release matrix catalog-driven. Resolve changes through normal merges, run all checks, record the new baseline and reset verification flags where evidence is invalidated.

## First push

The local main branch initially points at the untouched baseline. Do not publish that branch directly. After review and explicit push approval, verify that origin is still empty. If it has new work, inspect it and reconcile first. Otherwise fast-forward main to the approved PocketInk commit and push only the two branches.

```sh
git fetch origin
git ls-remote --heads origin
git switch main
git merge --ff-only develop
git push -u origin main
git switch develop
git push -u origin develop
```

Never force-push or push all upstream tags. Configure branch protection and required checks on GitHub. See [release approval](RELEASING.md).
