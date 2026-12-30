#!/usr/bin/env python3
"""Generate the GitHub Pages landing page and Flatpak descriptors for DMT.

The output directory must already contain repo/ (the signed OSTree repo)
and the .flatpak bundles. Writes index.html, repo/index.html, one
.flatpakrepo and one .flatpakref per KDE branch, and .nojekyll.
"""
from __future__ import annotations

import argparse
import html
import shutil
from pathlib import Path

CSS = """
:root{color-scheme:dark;--bg:#14161f;--panel:#1d2130;--text:#f2f4fa;--muted:#a9b2c9;
--accent:#ffb86b;--border:rgba(255,255,255,.09)}
*{box-sizing:border-box}
body{margin:0;font-family:"Noto Sans",system-ui,sans-serif;color:var(--text);
background:radial-gradient(circle at 20% 0%,rgba(255,184,107,.16),transparent 40%),
linear-gradient(180deg,#1a1d2b,var(--bg))}
main{width:min(920px,calc(100% - 32px));margin:0 auto;padding:48px 0 64px}
.hero{background:rgba(255,255,255,.03);border:1px solid var(--border);border-radius:24px;
padding:28px;box-shadow:0 18px 60px rgba(0,0,0,.3)}
h1{font-size:clamp(2rem,3vw,3rem);margin:4px 0 12px}
h2{font-size:1.1rem;color:var(--accent);margin:0 0 10px}
p,li{color:var(--muted);line-height:1.6}
strong{color:var(--text)} a{color:var(--accent)}
pre{background:#10121b;border-radius:14px;padding:14px;overflow-x:auto;white-space:pre-wrap}
code{font-family:"JetBrains Mono",monospace;font-size:.92rem}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:16px;margin-top:24px}
.card{background:var(--panel);border:1px solid var(--border);border-radius:18px;padding:18px}
.card h2{margin-top:0}
.shots{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:16px;margin-top:24px}
.shots figure{margin:0;background:var(--panel);border:1px solid var(--border);border-radius:18px;overflow:hidden}
.shots img{display:block;width:100%;height:auto}
.shots figcaption{padding:12px 16px;color:var(--muted)}
.shots figcaption strong{color:var(--text)}
.lead{max-width:65ch;font-size:1.05rem}
.block{margin-top:44px}
.block h2{font-size:1.5rem;color:var(--text);margin:0 0 12px;text-wrap:balance}
.block p{max-width:70ch}
:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
::selection{background:rgba(255,184,107,.35)}
"""


def page(title: str, body: str) -> str:
    return (
        "<!DOCTYPE html>\n<html lang=\"es\">\n<head>\n<meta charset=\"utf-8\">\n"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
        f"<title>{html.escape(title)}</title>\n<style>{CSS}</style>\n</head>\n"
        f"<body>\n<main><section class=\"hero\">\n{body}\n</section></main>\n</body>\n</html>\n"
    )


def build_flatpakrepo(*, repo_url: str, homepage: str, gpg_key_b64: str) -> str:
    return "\n".join([
        "[Flatpak Repo]",
        "Title=DMT",
        f"Url={repo_url}",
        f"Homepage={homepage}",
        "Comment=Repositorio Flatpak de la extensión de estilo DMT (GitHub Pages)",
        "Description=Repo OSTree firmado de org.kde.KStyle.DMT, publicado desde GitHub Actions.",
        f"GPGKey={gpg_key_b64}",
        "",
    ])


def build_flatpakref(*, app_id: str, repo_url: str, homepage: str, gpg_key_b64: str,
                     remote_name: str, runtime_repo_url: str, branch: str) -> str:
    return "\n".join([
        "[Flatpak Ref]",
        "Version=1",
        f"Name={app_id}",
        f"Branch={branch}",
        "Title=DMT",
        f"Url={repo_url}",
        f"SuggestRemoteName={remote_name}",
        f"Homepage={homepage}",
        f"RuntimeRepo={runtime_repo_url}",
        "IsRuntime=false",
        f"GPGKey={gpg_key_b64}",
        "",
    ])


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--output-dir", required=True)
    p.add_argument("--app-id", default="org.kde.KStyle.DMT")
    p.add_argument("--pages-base-url", required=True,
                   help="p. ej. https://neikon.github.io/DMT")
    p.add_argument("--homepage-url", required=True)
    p.add_argument("--remote-name", default="dmt")
    p.add_argument("--runtime-repo-url", default="https://flathub.org/repo/flathub.flatpakrepo")
    p.add_argument("--gpg-key-base64", required=True)
    p.add_argument("--commit", default="")
    p.add_argument("--version", default="")
    p.add_argument("--branches", default="6.10,6.11",
                   help="ramas KDE publicadas, separadas por comas")
    p.add_argument("--screenshots-dir", default="docs/screenshots",
                   help="capturas a publicar en la galería (PNG)")
    args = p.parse_args()
    esc = html.escape
    branches = [b.strip() for b in args.branches.split(",") if b.strip()]

    out = Path(args.output_dir)
    out.mkdir(parents=True, exist_ok=True)
    (out / "repo").mkdir(exist_ok=True)
    base = args.pages_base_url.rstrip("/")
    repo_url = f"{base}/repo/"
    flatpakrepo_name = f"{args.remote_name}.flatpakrepo"
    flatpakrepo_url = f"{base}/{flatpakrepo_name}"
    remote_add = f"flatpak remote-add --if-not-exists --from {args.remote_name} {flatpakrepo_url}"

    (out / flatpakrepo_name).write_text(
        build_flatpakrepo(repo_url=repo_url, homepage=args.homepage_url,
                          gpg_key_b64=args.gpg_key_base64), encoding="utf-8")
    refs = []
    for branch in branches:
        name = f"{args.app_id}.flatpakref"
        # One ref per branch; name the file by branch to avoid clobbering.
        name = f"{args.app_id}-{branch}.flatpakref"
        (out / name).write_text(
            build_flatpakref(app_id=args.app_id, repo_url=repo_url,
                             homepage=args.homepage_url, gpg_key_b64=args.gpg_key_base64,
                             remote_name=args.remote_name,
                             runtime_repo_url=args.runtime_repo_url, branch=branch),
            encoding="utf-8")
        refs.append((branch, name))
    (out / ".nojekyll").write_text("", encoding="utf-8")

    version_bits = []
    if args.version:
        version_bits.append(f"Versión <code>{esc(args.version)}</code>")
    if args.commit:
        version_bits.append(f"Última publicación: commit <code>{esc(args.commit[:12])}</code>")
    version_line = " · ".join(version_bits)
    installs = "".join(
        f"<pre><code>{esc(f'flatpak install {args.remote_name} {args.app_id}//{b}')}</code></pre>"
        for b in branches)
    bundle_items = "".join(
        f'<li><a href="{esc(f"{args.app_id}-{b}-x86_64.flatpak")}">'
        f"{esc(f'{args.app_id}-{b}-x86_64.flatpak')}</a> (bundle, instalación directa)</li>"
        for b in branches)
    ref_items = "".join(
        f'<li><a href="{esc(name)}">{esc(name)}</a></li>' for _, name in refs)

    # Gallery first: publish the representative screenshots from
    # docs/screenshots. Filenames follow <toolkit>-<light|dark>-<native|flatpak>.png;
    # captions derive from that convention (see docs/screenshots/README.md).
    shots_dir = Path(args.screenshots_dir)
    shots = sorted(shots_dir.glob("*.png")) if shots_dir.is_dir() else []
    if shots:
        (out / "screenshots").mkdir(exist_ok=True)
        for shot in shots:
            shutil.copy2(shot, out / "screenshots" / shot.name)
    labels = {"gtk": "GTK 4", "adwaita": "GTK 4 + libadwaita",
              "widgets": "Qt Widgets", "quick": "Qt Quick",
              "kirigami": "Kirigami", "panel": "Plasma panel",
              "veil": "Options popup (Frost/Veil)"}
    figures = ""
    for shot in shots:
        parts = shot.stem.split("-")
        caption = f"{labels.get(parts[0], parts[0].title())} · {parts[-2].title()} · {parts[-1].title()}"
        figures += (f'<figure><img src="screenshots/{esc(shot.name)}" '
                    f'alt="{esc(caption)}" loading="lazy">'
                    f"<figcaption><strong>{esc(caption)}</strong></figcaption></figure>\n")
    shots_grid = f'<div class="shots">{figures}</div>' if figures else \
        "<p>Aún no hay capturas publicadas.</p>"

    index_body = f"""
<h1>DMT</h1>
<p class="lead">Tema para KDE Plasma 6, fork mantenido de Darkly: superficies
inspiradas en Tokamak y paletas Material 3 para controles Qt, decoraciones de
ventana y el panel de Plasma. DMT Dark y DMT Light con colores derivados del
fondo de pantalla, GTK 4 y libadwaita opcionales, y el efecto Veil alrededor
de diálogos y popups.</p>
<p>{version_line}</p>
<p><a href="#galeria">Ver la galería</a> · <a href="#flatpak">Extensión Flatpak</a> ·
<a href="{esc(args.homepage_url)}">Código en GitHub</a></p>

<div class="block" id="galeria">
  <h2>Galería de capturas</h2>
  <p>Capturas representativas de DMT en la VM de verificación (Plasma Wayland),
  nativas y Flatpak, en oscuro y claro. Fuente y metadatos en
  <code>docs/screenshots/</code> del repo.</p>
  {shots_grid}
  <p><a href="gallery.html">Abrir la galería completa</a></p>
</div>

<div class="block" id="flatpak">
  <h2>Extensión Flatpak</h2>
  <p>Extensión de estilo <code>{esc(args.app_id)}</code> para KDE Plasma 6
  (Qt 6, x86_64): instala <code>dmt6.so</code> en el punto de extensión
  <code>org.kde.KStyle</code> del runtime <code>org.kde.Platform</code>.
  Solo es el plugin Qt; no instala decoraciones ni ajustes.</p>
  <div class="grid">
    <div class="card">
      <h2>1 · Añade el repositorio</h2>
      <pre><code>{esc(remote_add)}</code></pre>
      <p>El remote va firmado con GPG; no necesitas banderas especiales.</p>
    </div>
    <div class="card">
      <h2>2 · Instala la rama de tu app</h2>
      {installs}
      <p>Usa la rama que coincida con el runtime de la app
      (<code>flatpak info --show-runtime APP_ID</code>). Para actualizar:
      <code>flatpak update {esc(args.app_id)}</code></p>
    </div>
  </div>
  <div class="grid">
    <div class="card">
      <h2>Archivos</h2>
      <ul>
        <li><a href="{esc(flatpakrepo_name)}">{esc(flatpakrepo_name)}</a></li>
        {ref_items}
        {bundle_items}
        <li><a href="repo/">Repositorio OSTree en repo/</a></li>
      </ul>
    </div>
    <div class="card">
      <h2>Notas</h2>
      <ul>
        <li>El runtime y el SDK (<code>org.kde.Platform</code>) se resuelven desde Flathub.</li>
        <li>Código y pipeline: <a href="{esc(args.homepage_url)}">github.com/Neikon/DMT</a></li>
      </ul>
    </div>
  </div>
</div>

<div class="block" id="paquetes">
  <h2>Instalación por paquetes</h2>
  <p>Descarga el RPM de Fedora 45 (x86_64) o el DEB de Debian 13 (amd64) desde
  <a href="{esc(args.homepage_url)}/releases">GitHub Releases</a> (prerreleases
  de desarrollo) y después activa el tema global en Ajustes del Sistema.</p>
  <div class="grid">
    <div class="card">
      <h2>Fedora</h2>
      <pre><code>sudo dnf install ./dmt-*.rpm</code></pre>
    </div>
    <div class="card">
      <h2>Debian</h2>
      <pre><code>sudo apt install ./dmt_*.deb</code></pre>
    </div>
    <div class="card">
      <h2>Bazzite</h2>
      <pre><code>sudo rpm-ostree install ./dmt-*.rpm</code></pre>
      <p>Y reinicia en el nuevo despliegue.</p>
    </div>
  </div>
</div>
"""
    (out / "index.html").write_text(page("DMT", index_body), encoding="utf-8")

    gallery_body = f"""
<h1>DMT · Galería de capturas</h1>
<p>Capturas representativas de DMT en la VM de verificación (Plasma Wayland).
Fuente y metadatos en <code>docs/screenshots/</code> del repo.</p>
{shots_grid}
<p><a href="./">← Volver a la presentación</a></p>
"""
    (out / "gallery.html").write_text(page("DMT · Galería", gallery_body), encoding="utf-8")

    repo_body = f"""
<h1>repo/</h1>
<p>Esta página vive dentro del propio repositorio OSTree que sirve
<code>{esc(repo_url)}</code>: el mismo directorio que lee Flatpak al
instalar o actualizar. Está firmado con GPG y lo regenera GitHub Actions
en cada PR mergeado.</p>
<div class="grid">
  <div class="card">
    <h2>Usar este repo</h2>
    <pre><code>{esc(remote_add)}</code></pre>
    {installs}
  </div>
  <div class="card">
    <h2>Contenido publicado</h2>
    <ul>
      <li><a href="../{esc(flatpakrepo_name)}">{esc(flatpakrepo_name)}</a></li>
      {''.join(f'<li><a href="../{esc(n)}">{esc(n)}</a></li>' for _, n in refs)}
      <li><a href="../">← Volver a la presentación</a></li>
    </ul>
    <p>El grueso (config, refs, objetos y deltas) está en las carpetas
    <code>config/</code>, <code>refs/</code> y <code>objects/</code> de este
    mismo directorio.</p>
  </div>
</div>
"""
    (out / "repo" / "index.html").write_text(
        page("DMT · repo Flatpak", repo_body), encoding="utf-8")


if __name__ == "__main__":
    main()
