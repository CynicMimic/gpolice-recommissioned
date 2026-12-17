"""Qt surfaces for the shared projection, terrain, mesh, picking and camera code."""

import math
from types import SimpleNamespace

import cairo
from PySide6.QtCore import Qt, QPointF, QRectF, QTimer
from PySide6.QtGui import QColor, QImage, QPainter, QPen, QSurfaceFormat
from PySide6.QtOpenGLWidgets import QOpenGLWidget
from PySide6.QtWidgets import QWidget

import view_units as units
from canvas import PlanView, PALETTE
from elevation import ElevationView
from perspective import PerspectiveView
from model_view import ModelView


def pointer(event):
    modifiers = event.modifiers()
    flags = sum(
        flag
        for mod, flag in (
            (Qt.ShiftModifier, units.SHIFT),
            (Qt.ControlModifier, units.CONTROL),
            (Qt.AltModifier, units.ALT),
        )
        if modifiers & mod
    )
    button = {Qt.LeftButton: 1, Qt.MiddleButton: 2, Qt.RightButton: 3}.get(
        event.button() if hasattr(event, "button") else None, 0
    )
    return SimpleNamespace(x=event.position().x(), y=event.position().y(), state=flags, button=button)


class Input:
    def bind(self, key):
        self.view_key = key
        self.setFocusPolicy(Qt.StrongFocus)
        self.setMouseTracking(True)
        self.setMinimumSize(48, 44)
        self.setAccessibleName(key.title() + " viewport")

    def get_allocated_width(self):
        return self.width()

    def get_allocated_height(self):
        return self.height()

    def get_mapped(self):
        return self.isVisible()

    def grab_focus(self):
        self.setFocus()

    def queue_draw(self):
        self.update()

    def queue_render(self):
        self.update()

    def focusInEvent(self, event):
        self.host.activate(self.view_key)
        super().focusInEvent(event)

    def mousePressEvent(self, event):
        self.host.activate(self.view_key)
        self.press(self, pointer(event))

    def mouseMoveEvent(self, event):
        self.motion(self, pointer(event))

    def mouseReleaseEvent(self, event):
        self.release(self, pointer(event))

    def wheelEvent(self, event):
        delta = event.angleDelta().y() / 120 or event.pixelDelta().y() / 60
        self.zoom_by(pointer(event), -delta)
        event.accept()


def raster(width, height, scale, draw):
    """Draw directly into the Qt image. Cairo ARGB32 and QImage share native byte order."""
    image = QImage(width * scale, height * scale, QImage.Format_ARGB32_Premultiplied)
    image.setDevicePixelRatio(scale)
    image.fill(Qt.transparent)
    surface = cairo.ImageSurface.create_for_data(
        image.bits(), cairo.FORMAT_ARGB32, image.width(), image.height(), image.bytesPerLine()
    )
    surface.set_device_scale(scale, scale)
    draw(cairo.Context(surface))
    surface.flush()
    surface.finish()
    return image


class Orthographic(Input, QWidget):
    def get_scale_factor(self):
        return max(1, math.ceil(self.devicePixelRatioF()))

    def paintEvent(self, event):
        if not self.width() or not self.height():
            return
        try:
            image = raster(
                self.width(), self.height(), self.get_scale_factor(), lambda cr: self.draw(self, cr)
            )
        except Exception as exc:
            detail = f"{self.view_key} view failed · {exc}"
            self.host.notice(detail)
            with QPainter(self) as painter:
                painter.fillRect(self.rect(), QColor("#18232d"))
                painter.setPen(QColor("#ffd78c"))
                painter.drawText(self.rect(), Qt.TextWordWrap, detail)
            self.drawing_error = detail
            return
        self.drawing_error = None
        with QPainter(self) as painter:
            painter.drawImage(0, 0, image)

    def hideEvent(self, event):
        self.drag = None
        super().hideEvent(event)


class Plan(PlanView, Orthographic):
    def __init__(self, host):
        super().__init__()
        self.init_plan(host)
        self.bind("plan")


class Elevation(ElevationView, Orthographic):
    def __init__(self, host, key):
        super().__init__()
        self.init_elevation(host, "x" if key == "front" else "z")
        self.bind(key)

    def keyPressEvent(self, event):
        if event.key() == Qt.Key_Escape and self.drag:
            self.cancel()
        else:
            super().keyPressEvent(event)


class Markers(QWidget):
    """Keep marker text out of the GL material and object-ID passes."""

    def __init__(self, view):
        super().__init__(view)
        self.view = view
        self.setAttribute(Qt.WA_TransparentForMouseEvents)

    def paintEvent(self, event):
        view = self.view
        host = view.host
        with QPainter(self) as painter:
            if view.failure:
                painter.setPen(QColor("#ffd78c"))
                painter.drawText(self.rect(), Qt.AlignCenter | Qt.TextWordWrap, view.failure)
                return
            painter.setRenderHint(QPainter.Antialiasing)
            occupied = []
            for x, y, key, depth in sorted(
                getattr(view, "pick", ()), key=lambda pt: pt[2] not in host.selection
            ):
                if key not in host.scene or not self.rect().contains(round(x), round(y)):
                    continue
                obj = host.scene[key]
                selected = key in host.selection
                colour = QColor(PALETTE[obj.get("kind", "prop")])
                painter.setPen(QPen(colour, 1.6))
                radius = units.size(7 if selected else 3)
                painter.drawEllipse(QPointF(x, y), radius, radius)
                if not selected and not (
                    host.labels_on
                    and any(key in host.p.get(t, {}) for t in ("objects", "props", "lamps", "orbitals"))
                ):
                    continue
                metrics = painter.fontMetrics()
                name = metrics.elidedText(obj["name"], Qt.ElideRight, max(1, self.width() - 12))
                width = metrics.horizontalAdvance(name) + 10
                rect = QRectF(
                    max(0, min(x + 10, self.width() - width)),
                    max(0, min(y - 12, self.height() - metrics.height() - 4)),
                    width,
                    metrics.height() + 4,
                )
                if not selected and any(rect.intersects(r) for r in occupied):
                    continue
                occupied.append(rect)
                painter.fillRect(rect, QColor(19, 33, 44, 228))
                painter.drawText(rect, Qt.AlignCenter, name)


class GLSurface(QOpenGLWidget):
    def __init__(self):
        super().__init__()
        fmt = QSurfaceFormat()
        fmt.setRenderableType(QSurfaceFormat.OpenGL)
        fmt.setVersion(3, 2)
        fmt.setProfile(QSurfaceFormat.CoreProfile)
        fmt.setDepthBufferSize(24)
        self.setFormat(fmt)

    def lookup(self, name):
        return self.context().getProcAddress(name)

    def make_current(self):
        self.makeCurrent()

    def get_error(self):
        return None if self.context() and self.context().isValid() else "OpenGL 3.2 required"

    def get_scale_factor(self):
        return self.devicePixelRatioF()

    def attach_buffers(self):
        # Qt owns a nonzero framebuffer and replaces it when the pane resizes.
        self.context().functions().glBindFramebuffer(0x8D40, self.defaultFramebufferObject())

    def initializeGL(self):
        self.setup()
        self.context().aboutToBeDestroyed.connect(self.cleanup)

class ModelPreview(ModelView, GLSurface):
    def __init__(self, host, report):
        super().__init__()
        self.setMinimumSize(140, 150)
        self.setFocusPolicy(Qt.ClickFocus)
        self.setAccessibleName("3D model preview")
        self.init_model(host, report)

    def get_allocated_width(self):
        return self.width()

    def get_allocated_height(self):
        return self.height()

    def queue_render(self):
        self.update()

    def paintGL(self):
        self.render()

    def mousePressEvent(self, event):
        point = pointer(event)
        if point.button in (1, 3):
            self.drag = point.button, point.x, point.y

    def mouseMoveEvent(self, event):
        self.move_pointer(event.position().x(), event.position().y())

    def mouseReleaseEvent(self, event):
        self.drag = None

    def mouseDoubleClickEvent(self, event):
        self.reset_view()

    def wheelEvent(self, event):
        self.magnify(event.angleDelta().y() / 120 or event.pixelDelta().y() / 60)
        event.accept()

    def keyPressEvent(self, event):
        arrows = {Qt.Key_Left: "left", Qt.Key_Right: "right", Qt.Key_Up: "up", Qt.Key_Down: "down"}
        if not self.control(arrows.get(event.key(), event.text().lower())):
            super().keyPressEvent(event)


class Perspective(PerspectiveView, Input, GLSurface):
    def __init__(self, host):
        super().__init__()
        self.init_camera(host)
        self.bind("3d")
        self.markers = Markers(self)
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.tick)
        self.timer.start(24)

    def resizeGL(self, width, height):
        self.markers.setGeometry(self.rect())

    def paintGL(self):
        self.render(self, self.context())
        self.markers.update()

    def focusOutEvent(self, event):
        self.unfocus()
        super().focusOutEvent(event)

    def keyPressEvent(self, event):
        if not event.modifiers() & Qt.ControlModifier and self.movement_key(event, True):
            return
        super().keyPressEvent(event)

    def keyReleaseEvent(self, event):
        if not self.movement_key(event, False):
            super().keyReleaseEvent(event)

    def movement_key(self, event, down):
        names = {
            Qt.Key_Shift: "shift_l",
            Qt.Key_Up: "up",
            Qt.Key_Down: "down",
            Qt.Key_Left: "left",
            Qt.Key_Right: "right",
        }
        key = names.get(event.key(), chr(event.key()).lower() if 65 <= event.key() <= 90 else "")
        if key not in ("w", "a", "s", "d", "q", "e", *names.values()):
            return False
        if not event.isAutoRepeat():
            (self.keys.add if down else self.keys.discard)(key)
        return True
