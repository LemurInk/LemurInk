<p align="center">
  <a href="https://lemur.ink">
    <img src="docs/images/brand/lemur-ink-horizontal.svg" alt="LemurInk" width="560">
  </a>
</p>

# LemurInk

**Read freely.** Open-source firmware for FreeInk-based E-Ink readers, based on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader). The primary target is EEGOREAD A4.

Visit **[lemur.ink](https://lemur.ink)** or follow the project on **[GitHub](https://github.com/LemurInk/LemurInk)**.

This is a development checkout. There is no approved physical installation or public release. The [verification matrix](IMPLEMENTATION_STATUS.md) distinguishes desktop checks from physical acceptance.

## Try it on an Apple Silicon Mac

Install the [host prerequisites](DEVELOPMENT.md), open a terminal in this directory and run these commands.

```sh
make setup
make doctor
make sim
```

Choose **Browse Files → Night Train**. Swipe left to turn the page. Changes persist on a virtual card. No reader is required.

| Goal | Command |
| --- | --- |
| Compile the A4 application | `make build` |
| Build four firmware targets | `make build-all` |
| Run native and tooling tests | `make test` |
| Run the A4 and Firefox suites | `make test-ui` |
| Preview the website | `make website` |
| Prepare static pages | `make website-build` |
| Compare the recorded baseline | `make upstream-check` |

## Project resources

<img src="docs/images/brand/lemur-ink-square.svg" alt="LemurInk logo" width="112" align="right">

Read [development](DEVELOPMENT.md), [architecture](ARCHITECTURE.md), [testing](TESTING.md), [USB safety](FLASHING.md), [recovery](RECOVERY.md), [release gates](RELEASING.md), [domain setup](DOMAIN_SETUP.md) and [upstream synchronization](UPSTREAM_SYNC.md). See the [roadmap](ROADMAP.md) and [change log](CHANGELOG.md).

CrossPoint's original source carries the [MIT notice](LICENSE). The combined firmware includes wolfSSL and uses GPLv3. Keep the [third-party notices and source references](licenses/README.md) with builds. LemurInk retains CrossPoint's HAL, FreeInk SDK and Dessen revisions. The [desktop simulator](https://github.com/crosspoint-reader/crosspoint-simulator) is a pinned MIT-licensed build dependency.
