// Decodes WheelSpeedRR from a candump log using the ECU_WheelSpeed DBC definition.
// Signal: bit 32, 16-bit, little-endian, signed, scale 0.1 km/h

#include <iostream>
#include <fstream>
#include <string>
#include <sstream>

// From DBC: BO_ 1797 ECU_WheelSpeed, SG_ WheelSpeedRR : 32|16@1- (0.1,0)
#define TARGET_CAN_ID    1797
#define SIGNAL_START_BIT 32
#define SCALE_FACTOR     0.1
#define OFFSET           0.0

int main() {

    std::ifstream input_file("candump.log");
    std::ofstream output_file("output.txt");

    std::string current_line;

    while (std::getline(input_file, current_line)) {

        std::istringstream line_stream(current_line);

        std::string timestamp;
        std::string interface_name;
        std::string id_and_data;

        line_stream >> timestamp >> interface_name >> id_and_data;

        size_t hash_position = id_and_data.find('#');
        std::string id_hex_num   = id_and_data.substr(0, hash_position);
        std::string data_hex_num = id_and_data.substr(hash_position + 1);

        int can_id = std::stoi(id_hex_num, 0, 16);

        if (can_id != TARGET_CAN_ID) {
            continue;
        }

        unsigned char data_bytes[8] = {};
        int bytes_num = (int)data_hex_num.length() / 2;

        for (int i = 0; i < bytes_num; i++) {
            std::string one_byte_hex = data_hex_num.substr(i * 2, 2);
            data_bytes[i] = (unsigned char)std::stoi(one_byte_hex, 0, 16);
        }

        int byte_index           = SIGNAL_START_BIT / 8;
        int16_t raw_signal_value = (int16_t)(data_bytes[byte_index] | (data_bytes[byte_index + 1] << 8));

        double decoded_value = (raw_signal_value * SCALE_FACTOR) + OFFSET;

        output_file << timestamp << ": " << std::fixed << decoded_value << std::endl;
    }

    input_file.close();
    output_file.close();

    return 0;
}
