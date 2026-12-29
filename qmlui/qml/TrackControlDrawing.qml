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
        else if (kind === "midnight") { round(12, 12, 9.5); c.lineWidth = 1.35 * pen; draw("M12 12.5V6") }          // TRACK_APP_MIDNIGHT_R717: both hands at twelve
        else if (kind === "cross") draw("M5 5L19 19M19 5L5 19")
        // TRACK_APP_HANDS_R714: page 3's keys
        else if (kind.length > 4 && kind.substring(0, 4) === "hand")
        {
            var full = function(x, y, r) { c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2); c.fillStyle = ink; c.fill() }, k = kind.substring(4), i
            if (k === "SWING") { draw("M4 3h16M12 3L6 16"); round(5.2, 18, 2.6); c.globalAlpha = 0.45; draw("M12 3l6 13"); round(18.8, 18, 2.6) }
            else if (k === "BOUNCE") { draw("M3 5v14M21 5v14M4 17L20 11L8 5"); full(6.8, 4.6, 3) }
            else if (k === "SPIN") { round(12, 12, 9); full(12, 12, 2.4); draw("M12 7.4V3M6.5 12a5.5 5.5 0 0 1 2 -4.2M17.5 12a5.5 5.5 0 0 1 -2 4.2") }
            else if (k === "ROULETTE")
            {
                for (i = 1; i < 12; i++) full(12 + 9 * Math.sin(i * Math.PI / 6), 12 - 9 * Math.cos(i * Math.PI / 6), 1.7)
                full(12, 3, 3.4); draw("M12 9v4.5M9.8 11.6L12 13.8l2.2 -2.2")
            }
            else if (k === "PILLAR") { draw("M8 3h8M8 21h8M9.7 3v18M14.3 3v18"); c.globalAlpha = 0.7; draw("M6 8.2a6 6 0 0 0 0 7.6M18 8.2a6 6 0 0 1 0 7.6"); c.globalAlpha = 0.45; draw("M3.1 5.7a10 10 0 0 0 0 12.6M20.9 5.7a10 10 0 0 1 0 12.6") }     // TRACK_APP_PILLAR_R717
            else if (k === "SNAKE") { draw("M3.5 19.5c4 2.6 8.6 1.2 8 -2.6s-6 -4.2 -4.6 -8.2 6.6 -4.4 9.6 -2.6"); full(18.4, 7.3, 3) }      // TRACK_APP_SNAKE_R727
            else if (k === "HOP") { draw("M4.4 15.5C5.4 6.6 11 6.6 12 15.500"); draw("M12 15.5C13 9 18.200 9 19.400 15.500"); full(4.4, 18.4, 2.6); round(12, 18.4, 2.2); round(19.4, 18.4, 2.2) }      // TRACK_APP_HOP_R733
            else if (k === "THUNDER") { draw("M6.6 13.6a4.2 4.2 0 0 1 .5 -8.3 5.6 5.6 0 0 1 10.6 .9 3.8 3.8 0 0 1 .3 7.4"); c.beginPath(); c.moveTo(13.4, 9); c.lineTo(8.6, 16); c.lineTo(11.8, 16); c.lineTo(10.4, 22.5); c.lineTo(16, 14); c.lineTo(12.7, 14); c.closePath(); c.fillStyle = ink; c.fill() }      // TRACK_APP_THUNDER_R733
            else if (k === "GAMES") { draw("M4 3v9M20 12v9"); full(12, 12, 2.6); c.globalAlpha = 0.45; draw("M4.8 8.5L9.6 11M14.4 13L19.2 15.5") }      // TRACK_APP_GAMES_R733
            else if (k === "HARP") { draw("M3 6h18M3 10h18M3 14h18M3 18h18"); c.lineWidth = 2.6; draw("M12 3c2 3 -2 5 0 9s-1 6 0 9") }
            else if (k === "FIRE") draw("M12 21.5c-4 0 -6.6 -2.7 -6.6 -6.3 0 -3.9 3.2 -5.6 3.6 -9.7C11.8 7 13 9.2 13 11.3c1 -.7 1.5 -1.7 1.6 -3 2.5 1.9 4 4.3 4 7 0 3.6 -2.6 6.2 -6.6 6.2z")
            else if (k === "LASER") { draw("M3.5 4v16M3.5 6h16M3.5 10.7h11.5M3.5 15.3h7.5M3.5 20h3.5"); full(20, 6, 2.2); full(15.5, 10.7, 2.2); full(11.5, 15.3, 2.2); full(7.5, 20, 2.2) }
        }
        else if (kind === "down") draw("M5 9l7 7 7 -7")
        else if (kind === "again") draw("M6.5 16.8A7 7 0 1 0 6 9.2M5 4.5v5.2h5.2")
        else if (kind === "loop") draw("M12 12c-2.5 -4 -4.5 -5.5 -6.5 -5.5a5.5 5.5 0 0 0 0 11C10 17.5 14 6.5 18.5 6.5a5.5 5.5 0 0 1 0 11c-2 0 -4 -1.5 -6.5 -5.5z")
    }
}
