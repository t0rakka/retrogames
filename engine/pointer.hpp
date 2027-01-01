#pragma once
#include <mango/window/window.hpp>

namespace engine
{
    // Match Mango's canvas coordinates and buttons on native windows. Both
    // use backing pixels, including Retina displays. Capture only during drags.
    template<class Base>
    class PointerWindow : public Base
    {
        unsigned held = 0;

        void dispatch(double x, double y, unsigned buttons)
        {
            unsigned changed = held ^ buttons;
            if (!held && buttons && this->getPointerLockState() == mango::PointerLockState::Unlocked)
                this->setMouseCapture(true);
            if (held && !buttons)
                this->setMouseCapture(false);
            held = buttons;
            onPointer(x, y, buttons, changed);
        }

    protected:
        using Base::Base;
        virtual void onPointer(double x, double y, unsigned buttons, unsigned changed) = 0;
        virtual void onPointerBlur() = 0;

        void onFocus(bool focused) override
        {
            if (!focused)
            {
                held = 0;
                onPointerBlur();
            }
            Base::onFocus(focused);
        }

#ifdef __EMSCRIPTEN__
        void onMouse(double x, double y, unsigned buttons) override
        {
            dispatch(x, y, buttons & 3);
        }

        auto pointerExtent() const
        {
            return mango::math::int32x2(int(this->width()), int(this->height()));
        }
#else
        void onMouseMove(int x, int y) override
        {
            dispatch(x, y, held);
        }

        void onMouseClick(int x, int y, mango::MouseButton button, int count) override
        {
            if (button != mango::MOUSEBUTTON_LEFT && button != mango::MOUSEBUTTON_RIGHT)
                return;
            unsigned mask = button == mango::MOUSEBUTTON_LEFT ? 1 : 2;
            dispatch(x, y, count ? held | mask : held & ~mask);
        }

        auto pointerExtent() const { return this->getWindowSize(); }
#endif
    };
}
