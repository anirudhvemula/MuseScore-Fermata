# SPDX-License-Identifier: GPL-3.0-only
# Regenerate package artwork from the shared logo on Windows.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$source = [System.Drawing.Image]::FromFile((Join-Path $PSScriptRoot '..\NewLogo.png'))
$png = @{}
try {
    foreach ($size in @(16, 24, 32, 48, 64, 96, 128, 256, 512, 1024)) {
        $bitmap = [System.Drawing.Bitmap]::new($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        $stream = [System.IO.MemoryStream]::new()
        try {
            $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $graphics.DrawImage($source, 0, 0, $size, $size)
            $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
            $png[$size] = $stream.ToArray()
            [System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot "FermataAppIcon_${size}x${size}.png"), $png[$size])
        } finally {
            $stream.Dispose()
            $graphics.Dispose()
            $bitmap.Dispose()
        }
    }
} finally {
    $source.Dispose()
}
function Write-BigEndianLength([System.IO.Stream] $stream, [int] $length) {
    $bytes = [BitConverter]::GetBytes($length)
    if ([BitConverter]::IsLittleEndian) { [Array]::Reverse($bytes) }
    $stream.Write($bytes, 0, 4)
}
$body = [System.IO.MemoryStream]::new()
try {
    $types = @{ 16 = 'icp4'; 32 = 'icp5'; 64 = 'icp6'; 128 = 'ic07'; 256 = 'ic08'; 512 = 'ic09'; 1024 = 'ic10' }
    foreach ($size in @(16, 32, 64, 128, 256, 512, 1024)) {
        $tag = [Text.Encoding]::ASCII.GetBytes($types[$size])
        $body.Write($tag, 0, 4)
        Write-BigEndianLength $body ($png[$size].Length + 8)
        $body.Write($png[$size], 0, $png[$size].Length)
    }
    $output = [System.IO.File]::Create((Join-Path $PSScriptRoot 'FermataAppIcon.icns'))
    try {
        $tag = [Text.Encoding]::ASCII.GetBytes('icns')
        $output.Write($tag, 0, 4)
        Write-BigEndianLength $output ([int]$body.Length + 8)
        $body.Position = 0
        $body.CopyTo($output)
    } finally { $output.Dispose() }
} finally { $body.Dispose() }
