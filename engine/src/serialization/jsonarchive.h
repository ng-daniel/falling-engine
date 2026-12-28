#pragma once

#include <cstddef>

#include "json.hpp"
#include "serialization/archive.h"

namespace falling {

class JsonArchive : public Archive
{
public:
    enum class Mode
    {
        Reading,
        Writing
    };

    JsonArchive(Mode mode);

    bool Open(const std::filesystem::path& path) override;
    bool OpenFromMemory(const nlohmann::json& json);
    bool Save(const std::filesystem::path& path) override;

    bool IsReading() const override;
    bool IsWriting() const override;

    bool Contains(std::string_view key) const override;

    void BeginObject(std::string_view name = "") override;
    void EndObject() override;
    void BeginArray(std::string_view name);
    void EndArray();

    std::size_t GetSizeWhenInArray() const;

    void Read(std::string_view key, int& value) override;
    void Read(std::string_view key, uint32_t& value) override;
    void Read(std::string_view key, uint64_t& value);
    void Read(std::string_view key, float& value) override;
    void Read(std::string_view key, bool& value) override;
    void Read(std::string_view key, std::string& value) override;

    nlohmann::json& GetArray(std::string_view name = "");
    const nlohmann::json& GetArray(std::string_view name = "") const;

    void Write(std::string_view key, int value) override;
    void Write(std::string_view key, uint32_t value) override;
    void Write(std::string_view key, uint64_t value);
    void Write(std::string_view key, float value) override;
    void Write(std::string_view key, bool value) override;
    void Write(std::string_view key, const std::string& value) override;

    nlohmann::json Dump() const;

private:
    std::size_t& CurrentArrayIndex();

    Mode m_Mode;
    nlohmann::json m_Root;
    std::vector<nlohmann::json*> m_Stack;
    std::vector<std::size_t> m_ArrayIndices;
};

} // namespace falling
