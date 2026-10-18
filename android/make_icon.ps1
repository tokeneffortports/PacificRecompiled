# Draws the app icon (no game art): android/res/mipmap-xxxhdpi/ic_launcher.png
param([string]$out)
Add-Type -AssemblyName System.Drawing
$s = 192
$bmp = New-Object System.Drawing.Bitmap $s, $s
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = 'AntiAlias'
$g.TextRenderingHint = 'AntiAliasGridFit'
$g.Clear([System.Drawing.Color]::FromArgb(0, 0, 0, 0))
$bg = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 14, 22, 30))
$path = New-Object System.Drawing.Drawing2D.GraphicsPath
$r = 40
$path.AddArc(0, 0, $r, $r, 180, 90); $path.AddArc($s - $r, 0, $r, $r, 270, 90)
$path.AddArc($s - $r, $s - $r, $r, $r, 0, 90); $path.AddArc(0, $s - $r, $r, $r, 90, 90)
$path.CloseFigure()
$g.FillPath($bg, $path)
$pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 70, 215, 225)), 6
$g.DrawPath($pen, $path)
$font = New-Object System.Drawing.Font 'Segoe UI', 72, ([System.Drawing.FontStyle]::Bold), ([System.Drawing.GraphicsUnit]::Pixel)
$fmt = New-Object System.Drawing.StringFormat
$fmt.Alignment = 'Center'; $fmt.LineAlignment = 'Center'
$teal = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 70, 215, 225))
$g.DrawString('PR', $font, $teal, (New-Object System.Drawing.RectangleF 0, 0, $s, $s), $fmt)
$bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
