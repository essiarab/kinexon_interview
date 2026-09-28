## 2026-03-30 - In-Canvas Visual Feedback for Desktop Hotkey Actions
**Learning:** In desktop visualizers using OpenCV HighGUI, keyboard actions like saving a snapshot (`[S]`) only log to `stdout` by default. Users focused on the GUI window receive no visual confirmation that their keypress succeeded.
**Action:** Always complement stdout logs with transient HUD overlay notifications (e.g., status pill in header) to provide clear, immediate visual feedback directly inside the canvas.
