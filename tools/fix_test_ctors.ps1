$dir = "c:\ode\pled\test\test_native_render"
$pattern = '(WipeTravelEffect|SparkleOverlay|ColorLoopEffect|FillEffect|FlickerOverlay|IntensityInSpaceOverlay|IntensityInTimeOverlay|ComplementOverlay|FireBrightnessOverlay)\s+(\w+)\s*\(\s*\)'
$files = Get-ChildItem $dir -Filter "*.cpp"
foreach ($f in $files) {
    $c = [IO.File]::ReadAllText($f.FullName)
    $n = [System.Text.RegularExpressions.Regex]::Replace($c, $pattern, '$1 $2{}')
    if ($n -ne $c) {
        [IO.File]::WriteAllText($f.FullName, $n)
        Write-Host "Updated: $($f.Name)"
    }
}
Write-Host "Done."
