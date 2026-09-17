# R Bluesky

[English](README.md) | [한국어](README.ko.md) | [日本語](README.ja.md)

Bluesky の Web アプリと同じ見た目の、Haiku 用ネイティブ Bluesky クライアントです。

![R Bluesky](docs/screenshot.png)

## pkgman でインストール

32 ビット x86 の Haiku(x86_gcc2)で:

```sh
pkgman add-repo https://pkgman.rainygirl.com/x86_gcc2
pkgman install rbluesky_x86
```

インストール後、Deskbar -> Applications から **R Bluesky** を起動します。パッケージには
Inter フォントが含まれています。文字が Noto Sans のままなら、一度ログアウトするか再起動してください。

`pkgman add-repo` が `Operation not supported` で失敗する場合、そのイメージの
ネットワークキットに TLS がありません。`http://pkgman.rainygirl.com/x86_gcc2` を使ってください。
R Bluesky 自体は Bluesky への接続に TLS が必要です。

## ソースからインストール

Haiku のマシンで:

```sh
./install.sh              # ビルド、フォント、Deskbar メニューとデスクトップのアイコン
./install.sh --uninstall  # 削除
```

ハンドルとアプリパスワード(bsky.app -> 設定 -> プライバシーとセキュリティ -> アプリパスワード)で
ログインします。絵文字を表示するには `noto_emoji` も入れてください。

## AI 利用の告知

R Bluesky の一部は AI コーディングツール(Anthropic の Claude)の支援を受けて開発しました。
すべてのコードは作者がレビューし、テストしています。

## ライセンス

MIT。アイコンとデザイントークンは Bluesky の social-app(MIT)、フォントは Inter(SIL OFL 1.1)です。
[NOTICE](NOTICE) を参照してください。Bluesky と蝶のロゴは Bluesky Social PBC の商標で、
このアプリは非公式クライアントです。開発メモは [AGENTS.md](AGENTS.md) にあります。
