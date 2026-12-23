"""Replay the C engine's touch path for the deterministic bundled demo."""
import subprocess, tkinter as tk
from pathlib import Path
root=tk.Tk()
root.title("Voltnite | click buttons, Esc resets")
panel=tk.Label(root,borderwidth=0)
panel.pack()
history=[]
def draw(event=None):
    path=history+([f'{event.x},{event.y}'] if event else [])
    frame=Path('build/view.ppm')
    result=subprocess.run(['build/reader',*path,str(frame)],capture_output=True)
    if result.returncode==2:return
    result.check_returncode()
    history[:]=path
    panel.image=tk.PhotoImage(file=str(frame))
    panel.configure(image=panel.image)
def reset(event):
    history.clear()
    draw()
panel.bind('<Button-1>',draw)
root.bind('<Escape>',reset)
draw()
root.mainloop()
