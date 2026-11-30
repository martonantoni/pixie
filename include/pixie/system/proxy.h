#pragma once

template<class OWNER, class VALUE_TYPE, auto getter, auto setter> 
requires std::invocable<decltype(getter), OWNER&> 
      && std::invocable<decltype(setter), OWNER&, const VALUE_TYPE&>
      && std::convertible_to<std::invoke_result_t<decltype(getter), OWNER&>, VALUE_TYPE> 
class tProxy final
{
    OWNER& mOwner;
public:
    tProxy(OWNER& owner) : mOwner(owner) {}
    tProxy(const tProxy&) = delete;
    tProxy(tProxy&&) = delete;
    tProxy& operator=(const tProxy& other)
    {
        setter(mOwner, other.value());
        return *this;
    }
    template<class T> requires requires(const T& v) { static_cast<VALUE_TYPE>(v); }
    tProxy& operator=(const T& value)
    {
        setter(mOwner, static_cast<VALUE_TYPE>(value));
        return *this;
    }
    tProxy& operator=(tProxy&& other)
    {
        setter(mOwner, other.value());
        return *this;
    }
    template<class T> requires requires(T&& v) { static_cast<VALUE_TYPE>(v); }
    tProxy& operator=(const T& value)
    {
        setter(mOwner, static_cast<VALUE_TYPE>(value));
        return *this;
    }
    operator VALUE_TYPE() const { return getter(mOwner); }
    VALUE_TYPE value() const { return getter(mOwner); }
    tProxy& operator=(const VALUE_TYPE& value)  { setter(mOwner, value);                  return *this; }
    tProxy& operator+=(const VALUE_TYPE& value) { setter(mOwner, getter(mOwner) + value); return *this; }
    tProxy& operator-=(const VALUE_TYPE& value) { setter(mOwner, getter(mOwner) - value); return *this; }
    tProxy& operator*=(const VALUE_TYPE& value) { setter(mOwner, getter(mOwner) * value); return *this; }
    tProxy& operator/=(const VALUE_TYPE& value) { setter(mOwner, getter(mOwner) / value); return *this; }

    template<class T> requires std::convertible_to<decltype(std::declval<VALUE_TYPE>() + std::declval<T>()), VALUE_TYPE>
    VALUE_TYPE operator+(const T& value) const { return getter(mOwner) + value; }

    template<class T> requires std::convertible_to<decltype(std::declval<VALUE_TYPE>() - std::declval<T>()), VALUE_TYPE>
    VALUE_TYPE operator-(const T& value) const { return getter(mOwner) - value; }

    template<class T> requires std::convertible_to<decltype(std::declval<VALUE_TYPE>() * std::declval<T>()), VALUE_TYPE>
    VALUE_TYPE operator*(const T& value) const { return getter(mOwner) * value; }

    template<class T> requires std::convertible_to<decltype(std::declval<VALUE_TYPE>() / std::declval<T>()), VALUE_TYPE>
    VALUE_TYPE operator/(const T& value) const { return getter(mOwner) / value; }

    bool operator==(const VALUE_TYPE& value) const { return getter(mOwner) == value; }
    bool operator!=(const VALUE_TYPE& value) const { return getter(mOwner) != value; }
    template<std::constructible_from<VALUE_TYPE> T> operator T() const { return getter(mOwner); }
};


template<class OWNER, class VALUE_TYPE, auto getter, auto setter, typename CharT>
struct std::formatter<tProxy<OWNER, VALUE_TYPE, getter, setter>, CharT>: std::formatter<VALUE_TYPE, CharT>
{
    auto format(const tProxy<OWNER, VALUE_TYPE, getter, setter>& proxy, auto& ctx) const
    {
        return std::formatter<VALUE_TYPE, CharT>::format(static_cast<VALUE_TYPE>(proxy), ctx);
    }
};
