/*
  Q Light Controller Plus
  TrackControlWords.qml

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

// TRACK_APP_CONTROL2_R713: a word on one of CONTROL's tiles: gets smaller where it does not fit, never cut. (TrackControlCard.qml's own, in a file of its own
// since CONTROL has two pages)
import QtQuick

Text
{
    property real room: 100
    property real px: 14
    property real air: 0.08
    width: Math.min(Math.ceil(implicitWidth), Math.max(0, room))
    fontSizeMode: implicitWidth > room ? Text.HorizontalFit : Text.FixedSize
    minimumPixelSize: 9
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    textFormat: Text.PlainText
    color: "#FFFFFF"
    font.weight: Font.ExtraBold
    font.pixelSize: px
    font.letterSpacing: px * air
    font.wordSpacing: 0.08 * px
}
