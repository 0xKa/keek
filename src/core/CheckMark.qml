import QtQuick
import QtQuick.Shapes

Shape {
    id: check

    property color color: palette.highlight

    width: Metrics.copyIconSize
    height: Metrics.copyIconSize
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeColor: check.color
        strokeWidth: Metrics.checkStrokeWidth
        fillColor: "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        startX: check.width * 0.19
        startY: check.height * 0.53

        PathLine {
            x: check.width * 0.38
            y: check.height * 0.72
        }
        PathLine {
            x: check.width * 0.81
            y: check.height * 0.28
        }
    }
}
