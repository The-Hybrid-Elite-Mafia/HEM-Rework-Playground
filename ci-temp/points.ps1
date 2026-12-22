function Keys($k) { [Windows.Forms.SendKeys]::SendWait($k); Start-Sleep -Milliseconds 500 }
Click 0.791 0.501; Shot 'dlg-open'
Keys '^a'; Keys '172'; Shot 'dlg-typed'; Keys '{ENTER}'; Start-Sleep 3; Shot 'after-172'; Say 'typed 172 (want 172 True)'
Click 0.791 0.501; Keys '^a'; Keys '999'; Keys '{ENTER}'; Start-Sleep 3; Shot 'after-999'; Say 'typed 999 (want 172 True)'
Keys '{ESC}'; Start-Sleep 1; Shot 'after-esc'
Click 0.935 0.469; Start-Sleep 3; Say 'BPM /2 (want 86 True)'
Click 0.877 0.469; Start-Sleep 3; Say 'BPM x2 (want 172 True)'
Click 0.906 0.501; Start-Sleep 8; Shot 'after-again'; Say 'FIND BPM AGAIN (want 96 False)'
