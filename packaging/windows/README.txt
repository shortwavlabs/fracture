FRACTURE (Windows x86-64, VST3), by Shortwav Labs

Install: copy the whole FRACTURE.vst3 folder to C:\Program Files\Common Files\VST3 (needs
administrator rights), or for your user only to %LOCALAPPDATA%\Programs\Common\VST3. Use one
location, not both. Then rescan plug-ins in your host.
Upgrade: close the host, replace the folder, reopen. Your presets (%APPDATA%\Shortwav Labs\FRACTURE\Presets)
are not touched. Uninstall: delete the FRACTURE.vst3 folder.

Requirements: Windows 10 or 11, x86-64. The editor needs the Microsoft Edge WebView2 Runtime
(always present on Windows 11; on Windows 10 install the Evergreen runtime from Microsoft if the
editor does not open). Audio processing works without it.

The plug-in file FRACTURE.vst3\Contents\x86_64-win\FRACTURE.vst3 is signed (Properties > Digital
Signatures). Check the download: compare Get-FileHash with SHA256SUMS.txt from the release page.
Licence: LICENSE. Third-party components: THIRD-PARTY-NOTICES.txt.
Source code: https://github.com/shortwavlabs/fracture
