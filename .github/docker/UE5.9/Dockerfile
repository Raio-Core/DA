# Unreal Engine 5.9 Docker image for GitHub-hosted CI builds
# Based on Windows Server Core with Visual Studio 2022 Build Tools and UE 5.9
#
# Build: docker build -t ghcr.io/raio-core/da-ue59:latest .github/docker/UE5.9
# Run:   docker run --rm -v <workspace>:/github/workspace ghcr.io/raio-core/da-ue59:latest

FROM mcr.microsoft.com/windows/servercore:ltsc2022

SHELL ["powershell", "-Command", "$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue';"]

# Install Chocolatey
RUN Set-ExecutionPolicy Bypass -Scope Process -Force; \
    [System.Net.ServicePointManager]::SecurityProtocol = [System.Net.ServicePointManager]::SecurityProtocol -bor 3072; \
    iex ((New-Object System.Net.WebClient).DownloadString('https://community.chocolatey.org/install.ps1'))

# Install Visual Studio 2022 Build Tools + .NET 8 SDK + Windows SDK
RUN choco install visualstudio2022buildtools --package-parameters "--add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.Windows10SDK.22621 --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64" -y; \
    choco install dotnet-8.0-sdk -y; \
    choco install git -y; \
    choco install git-lfs -y; \
    choco install python -y; \
    choco install cmake -y; \
    choco install ninja -y

# Install Git LFS
RUN git lfs install

# Unreal Engine 5.9 must be installed manually (EULA-restricted, cannot be redistributed)
# Place UE_5.9 at D:\Game Engines\UE_5.9 or set UE_ROOT environment variable
ENV UE_ROOT=D:\Game Engines\UE_5.9

WORKDIR /github/workspace

CMD ["pwsh"]
