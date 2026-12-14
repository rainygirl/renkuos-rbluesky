# R Bluesky

[English](README.md) | [한국어](README.ko.md) | [日本語](README.ja.md)

Bluesky 웹 앱과 같은 모습의 Haiku용 네이티브 Bluesky 클라이언트입니다.

![R Bluesky](docs/screenshot.png)

## pkgman으로 설치

| Haiku | 명령 |
| --- | --- |
| 32비트 x86 (x86_gcc2) | `pkgman add-repo https://pkgman.rainygirl.com/x86_gcc2`<br>`pkgman install rbluesky_x86` |
| x86_64 | `pkgman add-repo https://pkgman.rainygirl.com/x86_64`<br>`pkgman install rbluesky` |
| arm64 | `pkgman add-repo http://pkgman.rainygirl.com/arm64`<br>`pkgman install rbluesky` |

네트워크 킷에 TLS가 없는 arm64 이미지에서는 OpenSSL(`libssl.so.3`)을 대신 씁니다.
이미지가 1970년으로 부팅되면 먼저 시계를 맞추십시오(`date -u MMDDhhmmYYYY`).

설치 후 Deskbar -> Applications에서 **R Bluesky**를 실행하십시오. 패키지에 Inter 글꼴이
들어 있습니다. 글자가 여전히 Noto Sans로 보이면 한 번 로그아웃하거나 재부팅하십시오.

`pkgman add-repo`가 `Operation not supported`로 실패하면 그 이미지의 네트워크 킷에
TLS가 없는 것입니다. 주소의 `https://`를 `http://`로 바꿔 쓰십시오.

또는 명령 한 줄로 설치할 수도 있습니다. 아키텍처에 맞는 저장소를 알아서 고릅니다([설명](https://github.com/rainygirl/renkuos-rappmarket/blob/main/README.ko.md)):

```sh
curl -fsSL https://raw.githubusercontent.com/rainygirl/renkuos-rappmarket/main/install.sh | sh -s -- rbluesky
```

## 소스에서 설치

Haiku 기기에서:

```sh
./install.sh              # 빌드, 글꼴 설치, Deskbar 메뉴와 바탕화면 아이콘
./install.sh --uninstall  # 제거
```

핸들과 앱 비밀번호(bsky.app -> 설정 -> 개인정보 및 보안 -> 앱 비밀번호)로 로그인하십시오.
이모지를 보려면 `noto_emoji`도 설치하십시오.

## AI 사용 고지

R Bluesky의 일부는 AI 코딩 도구(Anthropic Claude)의 도움을 받아 개발했습니다.
모든 코드는 작성자가 검토하고 테스트했습니다.

## 라이선스

MIT. 아이콘과 디자인 토큰은 Bluesky social-app(MIT), 글꼴은 Inter(SIL OFL 1.1)입니다.
[NOTICE](NOTICE)를 참고하십시오. Bluesky와 나비 로고는 Bluesky Social PBC의 상표이고, 이 앱은
비공식 클라이언트입니다. 개발 기록은 [AGENTS.md](AGENTS.md)에 있습니다.
