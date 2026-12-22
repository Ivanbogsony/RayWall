param([ValidateRange(5,86400)][int]$Seconds=915,[switch]$Stress)
$ErrorActionPreference='Stop'
if(Get-Process FrostWall -ErrorAction SilentlyContinue){throw 'Сначала выйдите из FrostWall через трей.'}
$exe=Join-Path $PSScriptRoot 'FrostWall.exe'
$mode=if($Stress){'--stress'}else{'--measure'}
$cpus=[Environment]::ProcessorCount
$clock=[Diagnostics.Stopwatch]::StartNew()
$p=Start-Process -FilePath $exe -ArgumentList $mode,$Seconds -PassThru -WindowStyle Hidden
$path=Join-Path $env:LOCALAPPDATA "FrostWall\tests\$($p.Id)"
$path
$data=[System.Collections.Generic.List[object]]::new()
$last=0.0
$cpu=0.0
$ded=$null
$shared=$null
$util=$null
$nextGPU=1
while(!$p.HasExited){
 $p.Refresh()
 if($p.HasExited){break}
 $t=$clock.Elapsed.TotalSeconds
 try{
  $cpuNow=$p.TotalProcessorTime.TotalSeconds
  $load=100*($cpuNow-$cpu)/[Math]::Max(.001,($t-$last))/$cpus
  $ws=$p.WorkingSet64
  $pb=$p.PrivateMemorySize64
  $cpu=$cpuNow
  $last=$t
 }catch{break}
 $ded=$null;$shared=$null;$util=$null
 if($t -ge $nextGPU){
  $nextGPU=$t+5
  try{
   $filter="Name LIKE 'pid_$($p.Id)_%'"
   $g=Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -Filter $filter | Where-Object Name -Like "pid_$($p.Id)_*"
   if($g){$ded=($g|Measure-Object -Property DedicatedUsage -Sum).Sum;$shared=($g|Measure-Object -Property SharedUsage -Sum).Sum}
   $e=Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -Filter $filter | Where-Object Name -Like "pid_$($p.Id)_*"
   if($e){$util=($e|Measure-Object -Property UtilizationPercentage -Maximum).Maximum}
  }catch{}
 }
 $data.Add([pscustomobject]@{seconds=[math]::Round($t,3);ws=$ws;private=$pb;cpuPercent=[math]::Round($load,3);gpuDedicated=$ded;gpuShared=$shared;gpuBusiestEnginePct=$util})
 $wait=if($t -lt 1.5){100}else{1000}
 $wait=[math]::Max(20,($wait-($clock.Elapsed.TotalSeconds-$t)*1000))
 [void]$p.WaitForExit([int]$wait)
}
$p.WaitForExit()
if(Test-Path $path){
 $data|Export-Csv (Join-Path $path 'counters.csv') -NoTypeInformation -Encoding UTF8
 Get-Content (Join-Path $path 'logs\FrostWall.log')
 $data | Measure-Object ws,private,cpuPercent,gpuShared,gpuDedicated,gpuBusiestEnginePct -Maximum -Average
}
if($p.ExitCode){throw "Код завершения $($p.ExitCode). См. журнал."}

