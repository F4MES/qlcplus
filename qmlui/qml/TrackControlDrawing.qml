/*
  Q Light Controller Plus
  TrackControlDrawing.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713: the mockup's own small drawings, on 24 x 24, for both pages of CONTROL
import QtQuick

Canvas
{
    property string kind: ""
    property color ink: "#FFFFFF"
    property real pen: 1.7
    height: width
    onKindChanged: requestPaint()
    onInkChanged: requestPaint()
    onPenChanged: requestPaint()
    onPaint:
    {
        var c = getContext("2d"); c.reset(); c.scale(width / 24, height / 24)
        c.strokeStyle = ink; c.lineWidth = pen; c.lineCap = "round"; c.lineJoin = "round"
        function round(x, y, r) { c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2); c.stroke() }
        function draw(d) { c.path = d; c.stroke() }
        function wall(d) { c.lineWidth = 5; c.lineCap = "butt"; draw(d) }
        if (kind === "bars") draw("M3 18h18v4H3zM5 15L2 4M10 15L8 2M15 15L16 2M20 15L23 4")
        else if (kind === "strobes") { draw("M3 2h18v20H3z"); round(8, 7, 2); round(16, 7, 2); round(8, 17, 2); round(16, 17, 2) }
        else if (kind === "heads") { round(12, 9, 6.5); draw("M4 9v10h16V9M3 22h18") }
        else if (kind === "laser")
        {
            round(12, 12, 2)
            draw("M12 9C5 -1 18 -1 15 9M15 12c10 -7 10 6 0 3M12 15c7 10 -6 10 -3 0M9 12C-1 19 -1 6 9 9")
        }
        else if (kind === "ball") { draw("M12 1.5v3.5"); round(12, 14, 8.5); draw("M3.5 14h17M5 9.5h14M5 18.5h14M12 5.5c-5 5 -5 12 0 17M12 5.5c5 5 5 12 0 17") }
        else if (kind === "hand")
        {
            c.beginPath()
            c.moveTo(8, 13); c.lineTo(8, 5.2); c.arc(9.7, 5.2, 1.7, Math.PI, 0); c.lineTo(11.4, 11)
            c.moveTo(11.4, 10.5); c.lineTo(11.4, 3.7); c.arc(13.1, 3.7, 1.7, Math.PI, 0); c.lineTo(14.8, 11)
            c.moveTo(14.8, 6); c.arc(16.5, 6, 1.7, Math.PI, 0); c.lineTo(18.2, 14.5)
            c.bezierCurveTo(18.2, 19, 15.5, 21.5, 11.8, 21.5); c.bezierCurveTo(8.5, 21.5, 7, 20, 5.5, 17.3)
            c.lineTo(3.3, 13.2); c.bezierCurveTo(2.7, 12, 4.4, 10.7, 5.6, 11.9); c.lineTo(8, 14.3)
            c.stroke()
        }
        // page 2: a room with the wall that is meant ...
        else if (kind === "left")  { draw("M9 3h12v18H9");   wall("M4.5 3v18") }
        else if (kind === "right") { draw("M15 3H3v18h12");  wall("M19.5 3v18") }
        else if (kind === "back")  { draw("M3 9v12h18V9");   wall("M3 4.5h18") }
        else if (kind === "dj")    { draw("M3 15V3h18v12");  wall("M3 19.5h18") }
        // ... and what stands
        else if (kind === "crowd")
        {
            draw("M12 1.5v3M6 2.5l1 2.7M18 2.5l-1 2.7"); round(12, 11, 2.6); round(4.8, 13.5, 2); round(19.2, 13.5, 2)
            draw("M7 22v-2.5a5 5 0 0 1 10 0V22M1.5 22v-1.7a3.3 3.3 0 0 1 4 -3.2M22.5 22v-1.7a3.3 3.3 0 0 0 -4 -3.2")
        }
        else if (kind === "roof")
        {
            draw("M1.5 4h21M1.5 7.5h21M1.5 11h21"); round(7, 17, 1.7); round(17, 17, 1.7); round(12, 16, 1.7)
            draw("M4 22.5a3 3 0 0 1 6 0M14 22.5a3 3 0 0 1 6 0")
        }
        else if (kind === "flip") { round(12, 12, 9.5); c.beginPath(); c.arc(12, 12, 9.5, -Math.PI / 2, Math.PI / 2); c.closePath(); c.fillStyle = ink; c.fill() }
        else if (kind === "lift") draw("M12 21V4M5 11l7 -7 7 7")
        else if (kind === "ink")
        {
            c.beginPath(); c.moveTo(12, 2.5); c.bezierCurveTo(15.6, 7.1, 18.8, 10.5, 18.8, 14.5); c.arc(12, 14.5, 6.8, 0, Math.PI)
            c.bezierCurveTo(5.2, 10.5, 8.4, 7.1, 12, 2.5); c.closePath(); c.fillStyle = ink; c.fill()
        }
        else if (kind === "cross") draw("M5 5L19 19M19 5L5 19")
        else if (kind === "again") draw("M6.5 16.8A7 7 0 1 0 6 9.2M5 4.5v5.2h5.2")
        else if (kind === "loop") draw("M12 12c-2.5 -4 -4.5 -5.5 -6.5 -5.5a5.5 5.5 0 0 0 0 11C10 17.5 14 6.5 18.5 6.5a5.5 5.5 0 0 1 0 11c-2 0 -4 -1.5 -6.5 -5.5z")
    }
}
