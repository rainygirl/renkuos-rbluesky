# R Bluesky

[English](README.md) | [한국어](README.ko.md) | [日本語](README.ja.md)

Bluesky の Web アプリと同じ見た目の、Haiku 用ネイティブ Bluesky クライアントです。

![R Bluesky](docs/screenshot.png)

## pkgman でインストール

| Haiku | コマンド |
| --- | --- |
| 32 ビット x86 (x86_gcc2) | `pkgman add-repo https://pkgman.rainygirl.com/x86_gcc2`<br>`pkgman install rbluesky_x86` |
| x86_64 | `pkgman add-repo https://pkgman.rainygirl.com/x86_64`<br>`pkgman install rbluesky` |
| arm64 | `pkgman add-repo http://pkgman.rainygirl.com/arm64`<br>`pkgman install rbluesky` |

ネットワークキットに TLS がない arm64 イメージでは、代わりに OpenSSL(`libssl.so.3`)を使います。
イメージが 1970 年で起動する場合は、先に時計を合わせてください(`date -u MMDDhhmmYYYY`)。

インストール後、Deskbar -> Applications から **R Bluesky** を起動します。パッケージには
Inter フォントが含まれています。文字が Noto Sans のままなら、一度ログアウトするか再起動してください。

`pkgman add-repo` が `Operation not supported` で失敗する場合、そのイメージの
ネットワークキットに TLS がありません。アドレスの `https://` を `http://` に変えてください。

または 1 行のコマンドでも入れられます。アーキテクチャに合うリポジトリを自動で選びます ([説明](https://github.com/rainygirl/renkuos-rappmarket/blob/main/README.ja.md)):

```sh
curl -fsSL https://raw.githubusercontent.com/rainygirl/renkuos-rappmarket/main/install.sh | sh -s -- rbluesky
```

## ソースからインストール

Haiku のマシンで:

```sh
./install.sh              # ビルド、フォント、Deskbar メニューとデスクトップのアイコン
./install.sh --uninstall  # 削除
```

ハンドルとアプリパスワード(bsky.app -> 設定 -> プライバシーとセキュリティ -> アプリパスワード)で
ログインします。絵文字を表示するには `noto_emoji` も入れてください。

## AI の利用について

R Bluesky の一部は AI コーディングツール (Anthropic の Claude) の支援を受けて開発しました。
すべてのコードは作者がレビューし、テストしています。

## ライセンス

MIT。アイコンとデザイントークンは Bluesky の social-app(MIT)、フォントは Inter(SIL OFL 1.1)です。
[NOTICE](NOTICE) を参照してください。Bluesky と蝶のロゴは Bluesky Social PBC の商標で、
このアプリは非公式クライアントです。開発メモは [AGENTS.md](AGENTS.md) にあります。
