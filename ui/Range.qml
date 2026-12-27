import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id:arena;objectName:"arena"
    property int strength:0
    property int algo:-1
    property real amplitude:0
    property real hz:6
    property int count:8
    property int hits:0
    property int attempts:0
    property int firstHits:0
    property bool first:true
    property double started:0
    property double stamp:0
    property real px:width*.5
    property real py:height*.5
    property real rawX:px
    property real rawY:py
    property real simX:px
    property real simY:py
    property real micros:0
    property var targets:[[.25,.5,28],[.74,.48,24],[.50,.21,20],[.51,.78,26],[.16,.25,20],[.82,.74,18],[.28,.78,24],[.74,.26,19]]
    readonly property var goal:targets[hits%targets.length]
    property bool ready:false
    signal complete(var score)
    color:root.bg;radius:14;clip:true;border.color:root.edge
    Accessible.role:Accessible.Pane;Accessible.name:"Pointing exercise. Click the ring using the center of the pointer."
    function begin(){
        bridge.resetFilter();hits=attempts=firstHits=0;first=true;started=stamp=0;ready=true
    }
    function updatePoint(x,y,now){
        if(!started)started=now
        if(stamp===now)return
        stamp=now
        let phase=2*Math.PI*hz*(now-started)/1000
        rawX=x;rawY=y;simX=x+amplitude*Math.sin(phase);simY=y+amplitude*.65*Math.cos(phase)
        let v=bridge.apply(simX,simY,(now-started)/1000,strength,algo,hz)
        px=v[0];py=v[1];micros=v[2]
    }
    function press(x,y){
        if(!ready)return
        let now=Date.now()
        if(!started)updatePoint(x,y,now)
        attempts++
        if(Math.hypot(px-width*goal[0],py-height*goal[1])<=goal[2]){
            if(first)firstHits++
            hits++;first=true
            if(hits===count){
                ready=false
                complete({accuracy:Math.round(100*firstHits/count),ms:Math.round((now-started)/count),misses:attempts-count})
            }
        }else{first=false;flash.restart()}
    }
    Rectangle{
        width:arena.goal[2]*2;height:width;radius:width/2
        x:arena.width*arena.goal[0]-radius;y:arena.height*arena.goal[1]-radius
        color:root.tint;border.color:flash.running?root.red:root.accent;border.width:3
        Rectangle{width:10;height:10;radius:5;anchors.centerIn:parent;color:parent.border.color}
    }
    Timer{id:flash;interval:220}
    Rectangle{
        visible:mouse.containsMouse; x:arena.px-7;y:arena.py-7;width:14;height:14;radius:7;color:root.ink;border.width:2;border.color:root.bg
    }
    MouseArea{
        id:mouse;anchors.fill:parent;hoverEnabled:true
        cursorShape:arena.ready?Qt.BlankCursor:Qt.ArrowCursor
        onEntered:bridge.resetFilter()
        onPositionChanged:e=>{if(arena.ready)arena.updatePoint(e.x,e.y,Date.now())}
        onPressed:e=>arena.press(e.x,e.y)
    }
    Timer{interval:8;repeat:true;running:arena.ready&&mouse.containsMouse
        onTriggered:arena.updatePoint(mouse.mouseX,mouse.mouseY,Date.now())}
}
