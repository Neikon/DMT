#!/usr/bin/env bash
set -euo pipefail

# One-time setup for the DMT Flatpak Pages repo signing key.
# Generates a dedicated key (random passphrase), stores the private key
# and passphrase as GitHub Actions secrets (FLATPAK_GPG_*), and keeps a
# local backup under ~/.local/share/dmt/ (mode 600). Never reuse the
# neifinance key. Run again only to rotate: old signatures stop matching
# once the secret changes, so rotate deliberately.
backup_dir="${HOME}/.local/share/dmt"
mkdir -p "$backup_dir"
chmod 700 "$backup_dir"

passphrase_file="$backup_dir/flatpak-signing-passphrase"
if [[ -e "$passphrase_file" ]]; then
    printf 'Backup already exists at %s; refusing to generate a second key.\n' "$backup_dir" >&2
    exit 1
fi

passphrase="$(head -c 32 /dev/urandom | od -An -tx1 | tr -d ' \n')"
params="$(mktemp)"
trap 'rm -f "$params"' EXIT
cat > "$params" <<EOF
%no-protection
Key-Type: RSA
Key-Length: 4096
Name-Real: DMT Flatpak Pages
Name-Comment: DMT style extension signing key
Name-Email: flatpak-dmt@neikon.github.io
Expire-Date: 0
%commit
EOF
gpg --batch --pinentry-mode loopback --passphrase "$passphrase" \
    --gen-key "$params" >/dev/null
key_id="$(gpg --batch --with-colons --list-secret-keys 'flatpak-dmt@neikon.github.io' \
    | awk -F: '/^fpr:/{print $10; exit}')"
[[ -n "$key_id" ]] || { printf 'No signing key generated\n' >&2; exit 1; }

gpg --batch --pinentry-mode loopback --passphrase "$passphrase" \
    --armor --export-secret-keys "$key_id" > "$backup_dir/flatpak-signing-key.asc"
chmod 600 "$backup_dir/flatpak-signing-key.asc"
printf '%s' "$passphrase" > "$passphrase_file"
chmod 600 "$passphrase_file"

printf 'Key %s generated. Setting GitHub secrets...\n' "$key_id"
gh secret set FLATPAK_GPG_PRIVATE_KEY --repo Neikon/DMT < "$backup_dir/flatpak-signing-key.asc"
gh secret set FLATPAK_GPG_PASSPHRASE --repo Neikon/DMT --body "$passphrase"
printf 'Done. Backup kept in %s (private key + passphrase, mode 600).\n' "$backup_dir"
printf 'Public fingerprint: %s\n' "$key_id"
