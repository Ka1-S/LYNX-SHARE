# REA round 192c: does a plug-in window's place, size or Scaling change the project?

Question (0.1.36): LYNX keeps a channel window's drawn size with the project. Does FL Studio count such a change as a
change of the project, and where does it keep it?

Method: FL Studio 2026.1.7 on the study install, tried live by mouse, nothing recorded or exported. A test project (the
Empty template, 3x Osc, Patcher) was saved before each step. After the step, File > New: FL asks to save first when the
project has changed. Clean-room: behaviour described in our own words.

| Step | FL asks to save? |
|---|---|
| a channel's plug-in window (3x Osc) moved by its title bar | no |
| a resizable plug-in window (Patcher; 3x Osc has one size) drawn larger by its corner | no |
| the plug-in window's menu > Scaling > 125 % (3x Osc; Patcher's menu has no Scaling) | no |

- The window's place is saved with the project: opened again, its plug-in windows come back open where they were when it
  was saved, not where one of them was moved to after that.
- The Scaling is not. The project had been saved before the change to 125 %, and 3x Osc still came back at 125 %. FL keeps
  it outside the project, for the plug-in; where exactly was not looked up.
- Closing a plug-in's window and opening it again does not ask either. 3x Osc, closed with its X and opened from its Channel rack
  button, came back at another place.
- After Ctrl+S, closing FL and starting it again: Patcher's window was open at its place, and 3x Osc, closed before saving, stayed
  closed. The 125 % of 3x Osc, never saved in a project, was still in force.
- The drawn size is not kept. Patcher was drawn from about 607 x 528 to about 1000 x 555, saved, FL closed and started, the project
  opened: at its saved place, but at the old size (picture taken with nothing in front and the file's name in the title).

Not tried: the Scaling of an effect's window.

## LYNX, and one difference kept on purpose

- Moving a window does not mark the project as changed (read in the code), and neither does drawing it larger (seen on Windows: no
  "*" in the title, no Scaling in the saved file). Not marking it is as in FL. Its place
  and size are saved with the project; FL saves the place only. LYNX does more here on
  purpose: a window drawn larger comes back as large. On macOS the system tells
  when such a drag has ended, and the code then writes the Scaling, so there it may mark the project: not tried.
- A channel window's Scaling (its menu) is part of the channel, in the project file, and marks the project as changed. FL does
  neither. LYNX stays with it, as in 0.1.35.1: with the mark gone and the Scaling still in the project, closing LYNX would lose the
  setting without a word. To do it as FL does, the Scaling would first have to live outside the project, for each instrument,
  with a rule for the values in projects that already have one.
