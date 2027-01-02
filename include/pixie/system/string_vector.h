#pragma once

#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
#include <ranges>
#include <algorithm>
#include <numeric>
#include <charconv>
#include <stdexcept>
#include <system_error>

using cIntVector = std::vector<int>;

// Can store either:
// - std::string, the name of the type is then cStringVector
// - std::string_view, the name of the type is then cStringViewVector

// Can be constructed from:
// - std::string
// - std::string_view
// - const char*
// - from a container of strings (e.g. std::vector<std::string>)

template<class T> concept cStringVectorSupportedStoredTypes =
    std::same_as<T, std::string> ||
    std::same_as<T, std::string_view>;

template<class T> concept cStringVectorSupportedSource =
    std::same_as<std::decay_t<T>, std::string> ||
    std::same_as<std::decay_t<T>, std::string_view> ||
    std::is_convertible_v<T, const char*>;

template<class T> concept cStringVectorDelimeter = 
    requires(const std::string_view sv, const T & t) 
    {
        { sv.find_first_of(t) } -> std::convertible_to<std::size_t>;
    };

template<class T> concept cStringContainer = requires(T t)
{
    t.begin();
    t.end();
    *t.begin();
    std::string(*t.begin());
};

template<cStringVectorSupportedStoredTypes StoredType>
class tStringVector : public std::vector<StoredType>
{
    using base = std::vector<StoredType>;
    void addFields(
        const cStringVectorSupportedSource auto& source,
        const cStringVectorDelimeter auto& delimeters,
        bool emptyFieldsAllowed);
    static void trim(StoredType& s);
public:
    tStringVector() {}
    tStringVector(const cStringContainer auto& source);
    tStringVector(
        const cStringVectorSupportedSource auto& source,
        const cStringVectorDelimeter auto& delimeters, 
        bool emptyFieldsAllowed = true);
    void fromString(
        const cStringVectorSupportedSource auto& source,
        const cStringVectorDelimeter auto& delimeters, 
        bool emptyFieldsAllowed = true);
    void trimAll();
    std::string toString(const std::string& separator) const;
    void fromIntVector(const cIntVector& intVector) requires std::same_as<StoredType, std::string>;
    cIntVector toIntVector() const;
};

using cStringVector = tStringVector<std::string>;
using cStringViewVector = tStringVector<std::string_view>;

template<cStringVectorSupportedStoredTypes StoredType>
void tStringVector<StoredType>::addFields(
    const cStringVectorSupportedSource auto& source,
    const cStringVectorDelimeter auto& delimeters, 
    bool emptyFieldsAllowed)
{
    std::string_view sourceView(source);
    std::string::size_type start = 0;
    std::string::size_type end = sourceView.find_first_of(delimeters);
    while (end != std::string::npos)
    {
        if (emptyFieldsAllowed || end > start)
            this->emplace_back(sourceView.substr(start, end - start));
        start = end + 1;
        end = sourceView.find_first_of(delimeters, start);
    }
    if (emptyFieldsAllowed || start < sourceView.size())
        this->emplace_back(sourceView.substr(start));
}

template<cStringVectorSupportedStoredTypes StoredType>
tStringVector<StoredType>::tStringVector(
    const cStringVectorSupportedSource auto& source,
    const cStringVectorDelimeter auto& delimeters,
    bool emptyFieldsAllowed)
{
    this->reserve(4);
    addFields(source, delimeters, emptyFieldsAllowed);
}

template<cStringVectorSupportedStoredTypes StoredType>
void tStringVector<StoredType>::fromString(
    const cStringVectorSupportedSource auto& source,
    const cStringVectorDelimeter auto& delimeters,
    bool emptyFieldsAllowed)
{
    this->clear(); this->reserve(4);
    addFields(source, delimeters, emptyFieldsAllowed);
}

template<cStringVectorSupportedStoredTypes StoredType>
std::string tStringVector<StoredType>::toString(const std::string& separator) const
{
    return std::accumulate(
        this->begin(), 
        this->end(), 
        std::string(), 
            [&separator](const std::string& a, const StoredType& b) 
            { 
                if constexpr (std::same_as<StoredType, std::string>)
                    return a.empty() ? b : a + separator + b; 
                else
                {
                    if(a.empty())
                        return std::string(b);
                    std::string result = a + separator;
                    result.reserve(result.size() + b.size());
                    result.insert(result.end(), b.begin(), b.end());
                    return result;
                }
            });
}

template<cStringVectorSupportedStoredTypes StoredType>
void tStringVector<StoredType>::fromIntVector(const cIntVector& intVector) requires std::same_as<StoredType, std::string>
{
    this->resize(intVector.size());
    for (auto&& [idx, value] : std::views::enumerate(intVector))
        (*this)[idx] = std::to_string(value);
}

template<cStringVectorSupportedStoredTypes StoredType>
cIntVector tStringVector<StoredType>::toIntVector() const
{
    cIntVector intVector;
    intVector.reserve(this->size());

    for (StoredType s : *this)
    {
        trim(s);

        if (s.empty())
        {
            intVector.push_back(0);
            continue;
        }

        int value = 0;
        const auto parsed = std::from_chars(s.data(), s.data() + s.size(), value);

        if (parsed.ec == std::errc::result_out_of_range)
            throw std::out_of_range("Integer value out of range");
        if (parsed.ec != std::errc{})
            throw std::invalid_argument("Invalid number format");

        // parsed.ptr is intentionally not checked: trailing junk is ignored.
        intVector.push_back(value);
    }

    return intVector;
}

template<cStringVectorSupportedStoredTypes StoredType>
void tStringVector<StoredType>::trim(StoredType& s)
{
    auto left = std::find_if_not(s.begin(), s.end(), [](int c) { return std::isspace(c); });
    auto right = std::find_if_not(s.rbegin(), s.rend(), [](int c) { return std::isspace(c); });
    s = s.substr(left - s.begin(), right.base() - left);
}

template<cStringVectorSupportedStoredTypes StoredType>
void tStringVector<StoredType>::trimAll()
{
    for (auto& s : *this)
        trim(s);
}

template<cStringVectorSupportedStoredTypes StoredType>
template<cStringContainer T> tStringVector<StoredType>::tStringVector(const T& source)
{
    for (auto& s : source)
        this->emplace_back(s);
}