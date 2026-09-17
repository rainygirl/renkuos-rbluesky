# R Bluesky

[English](README.md) | [한국어](README.ko.md) | [日本語](README.ja.md)

A native Bluesky client for Haiku that looks like the Bluesky web app.

![R Bluesky](docs/screenshot.png)

## Install with pkgman

On 32-bit x86 Haiku (x86_gcc2):

```sh
pkgman add-repo https://pkgman.rainygirl.com/x86_gcc2
pkgman install rbluesky_x86
```

Then start **R Bluesky** from Deskbar -> Applications. The package includes the
Inter font; if text still appears in Noto Sans, log out or reboot once.

If `pkgman add-repo` fails with `Operation not supported`, the network kit of
that image has no TLS; use `http://pkgman.rainygirl.com/x86_gcc2` instead.
R Bluesky itself needs TLS to reach Bluesky.

## Install from source

On the Haiku machine:

```sh
./install.sh              # build, install the fonts, Deskbar menu and Desktop icon
./install.sh --uninstall  # remove it again
```

Sign in with your handle and an app password (bsky.app -> Settings -> Privacy
and security -> App passwords). For emoji, also install `noto_emoji`.

## AI disclosure

Parts of R Bluesky were developed with the assistance of AI coding tools
(Anthropic's Claude). All code has been reviewed and tested by the author.

## License

MIT. Icons and design tokens come from Bluesky's social-app (MIT) and the font
is Inter (SIL OFL 1.1); see [NOTICE](NOTICE). Bluesky and the butterfly logo
are trademarks of Bluesky Social PBC; this is an unofficial client.
Development notes are in [AGENTS.md](AGENTS.md).
