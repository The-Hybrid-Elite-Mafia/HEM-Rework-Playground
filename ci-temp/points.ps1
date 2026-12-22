function Keys($k) { [Windows.Forms.SendKeys]::SendWait($k); Start-Sleep -Milliseconds 500 }
Click 0.791 0.501; Keys '^a'; Keys '172'; Keys '{ENTER}'; Start-Sleep 3; Say 'typed 172 (want 172 True)'
Rename-Item "$lib\Audio\Test Beat.wav" 'gone.wav'
Click 0.906 0.501; Start-Sleep 4; Shot 'missing'; Say 'file missing, FIND BPM AGAIN (want 172 True)'
Set-Content "$lib\Audio\Test Beat.wav" 'not audio'
Click 0.906 0.501; Start-Sleep 4; Shot 'broken'; Say 'file broken, FIND BPM AGAIN (want 172 True)'
Remove-Item "$lib\Audio\Test Beat.wav"; Rename-Item "$lib\Audio\gone.wav" 'Test Beat.wav'
Click 0.906 0.501; Start-Sleep 8; Shot 'found'; Say 'file back, FIND BPM AGAIN (want 96 False)'
