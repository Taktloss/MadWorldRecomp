#!/bin/bash
# werkzeug.sh linux-x64|win-x64: Einrichtung mit Uebersetzer und .NET-Laufzeit nach work/paket/werkzeug-…
# Nimmt nur, was schon im NuGet-Ordner liegt (Microsoft.NETCore.App.Runtime 9.0.21), nuget.config sperrt das Netz.
set -euo pipefail
cd "$(dirname "$0")"; W=$PWD/../../work/paket
rm -rf "$W/werkzeug-$1"
# VERSION aus der Umgebung waere fuer MSBuild die Version dieses Werkzeugs. Die Release-Version
# beginnt mit "v" und ist dort ungueltig.
# NuGetAudit wuerde fuer die Sicherheitsabfrage ins Netz gehen; der Paketbau soll offline bleiben.
env -u VERSION dotnet publish einrichtung/Einrichtung.csproj -c Release -r "$1" --self-contained -p:RuntimeFrameworkVersion=9.0.21 -p:DebugType=none \
  -p:NuGetAudit=false -p:UseArtifactsOutput=true -p:ArtifactsPath="$W/artefakte/$1" -o "$W/werkzeug-$1" -v quiet -nologo
