# Security Policy

DarkAge is in development and has no public release yet. Security fixes go to `master`.

## Reporting a vulnerability

Please do not open a public issue for a security problem. Use GitHub's private reporting instead: open the repository's **Security** tab and choose **Report a vulnerability**. If that button is not shown, contact the maintainers through their GitHub profiles ([@Raioix](https://github.com/Raioix), [@Raiocore](https://github.com/Raiocore)) and ask for a private channel.

Please include what you found, how to reproduce it and what it could affect.

## What is in scope

- The game's C++ code under `Source/`, especially anything a client can send to the server (request RPCs, chat, admin commands).
- Server hosting and packaging scripts under `scripts/`.
- GitHub Actions workflows under `.github/workflows/`.

Unreal Engine itself and third-party plugins are out of scope; report those to Epic Games or the plugin's author.

## For contributors

- Never commit secrets, keys, passwords, IP addresses or personal paths.
- Keep the server authoritative: never trust a client with items, coin, positions it computed or permissions. See [Networking and Server Authority](Docs/Wiki/Networking-and-Server-Authority.md).
