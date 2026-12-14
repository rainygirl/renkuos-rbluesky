# R Bluesky

[English](README.md) | [한국어](README.ko.md) | [日本語](README.ja.md)

A native Bluesky client for Haiku that looks like the Bluesky web app.

![R Bluesky](docs/screenshot.png)

## Install with pkgman

| Haiku | Commands |
| --- | --- |
| 32-bit x86 (x86_gcc2) | `pkgman add-repo https://pkgman.rainygirl.com/x86_gcc2`<br>`pkgman install rbluesky_x86` |
| x86_64 | `pkgman add-repo https://pkgman.rainygirl.com/x86_64`<br>`pkgman install rbluesky` |
| arm64 | `pkgman add-repo http://pkgman.rainygirl.com/arm64`<br>`pkgman install rbluesky` |

On arm64 images whose network kit has no TLS, R Bluesky uses OpenSSL
(`libssl.so.3`) instead; set the clock first if the image boots in 1970
(`date -u MMDDhhmmYYYY`).

Then start **R Bluesky** from Deskbar -> Applications. The package includes the
Inter font; if text still appears in Noto Sans, log out or reboot once.

If `pkgman add-repo` fails with `Operation not supported`, the network kit of
that image has no TLS; use `http://` instead of `https://` in the address.

Or with one command, which picks the repository for the architecture by itself ([how it works](https://github.com/rainygirl/renkuos-rappmarket#install-with-one-command)):

```sh
curl -fsSL https://raw.githubusercontent.com/rainygirl/renkuos-rappmarket/main/install.sh | sh -s -- rbluesky
```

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
