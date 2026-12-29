// Version 1: virtual functions
//
// A sensor driver that requires an I2C driver. It accepts every I2C driver, so
// both sensors use the same code, which takes 940 bytes. Each I2C driver also
// has a vtable of 12 bytes.
//
// The functions of the I2C drivers are only declared, so the output shows only
// the code of the sensor driver.

#include <stddef.h>
#include <stdint.h>

struct vector3
{
  int64_t x;
  int64_t y;
  int64_t z;
};

class i2c
{
public:
  virtual void transaction(uint8_t p_address,
                           uint8_t const* p_data_out,
                           size_t p_out_size,
                           uint8_t* p_data_in,
                           size_t p_in_size) = 0;
};

class hardware_i2c final : public i2c
{
public:
  void transaction(uint8_t p_address,
                   uint8_t const* p_data_out,
                   size_t p_out_size,
                   uint8_t* p_data_in,
                   size_t p_in_size) override;
};

class bit_bang_i2c final : public i2c
{
public:
  void transaction(uint8_t p_address,
                   uint8_t const* p_data_out,
                   size_t p_out_size,
                   uint8_t* p_data_in,
                   size_t p_in_size) override;
};

class my_sensor
{
public:
  my_sensor(i2c& p_bus, uint8_t p_address);
  void range(uint8_t p_setting);
  vector3 acceleration();
  vector3 angular_velocity();
  int64_t temperature();

private:
  void select_bank(uint8_t p_bank);
  void write(uint8_t p_register, uint8_t p_value);
  void modify(uint8_t p_register, uint8_t p_mask, uint8_t p_value);
  vector3 read_vector(uint8_t p_register, int64_t p_scale, int p_shift);

  i2c* m_bus;
  uint8_t m_address;
  uint8_t m_range = 0;
  bool m_found = false;
};

my_sensor::my_sensor(i2c& p_bus, uint8_t p_address)
  : m_bus(&p_bus)
  , m_address(p_address)
{
  uint8_t const id_register = 0x00;
  uint8_t id = 0;
  select_bank(0);
  m_bus->transaction(m_address, &id_register, 1, &id, 1);
  m_found = id == 0xEA;
  write(0x06, 0x80);  // reset
  write(0x06, 0x01);  // wake up
  write(0x07, 0x00);  // turn on every axis
  range(0);
}

void my_sensor::range(uint8_t p_setting)
{
  m_range = p_setting & 0x03;
  select_bank(2);
  modify(0x14, 0x06, m_range << 1);
  modify(0x01, 0x06, m_range << 1);
  select_bank(0);
}

vector3 my_sensor::acceleration()
{
  return read_vector(0x2D, 9'806'650LL << m_range, 14);
}

vector3 my_sensor::angular_velocity()
{
  return read_vector(0x33, 250'000'000LL << m_range, 15);
}

int64_t my_sensor::temperature()
{
  uint8_t const temperature_register = 0x39;
  uint8_t data[2];
  m_bus->transaction(m_address, &temperature_register, 1, data, 2);
  auto const sample = static_cast<int16_t>((data[0] << 8) | data[1]);
  return ((sample * 2'995'177LL) / 1000) + 294'150'000LL;
}

void my_sensor::select_bank(uint8_t p_bank)
{
  write(0x7F, p_bank << 4);
}

void my_sensor::write(uint8_t p_register, uint8_t p_value)
{
  uint8_t const data[2] = { p_register, p_value };
  m_bus->transaction(m_address, data, 2, nullptr, 0);
}

void my_sensor::modify(uint8_t p_register, uint8_t p_mask, uint8_t p_value)
{
  uint8_t current = 0;
  m_bus->transaction(m_address, &p_register, 1, &current, 1);
  write(p_register, (current & ~p_mask) | (p_value & p_mask));
}

vector3 my_sensor::read_vector(uint8_t p_register, int64_t p_scale, int p_shift)
{
  uint8_t data[6];
  m_bus->transaction(m_address, &p_register, 1, data, 6);
  auto const axis = [&](int p_index) {
    auto const sample =
      static_cast<int16_t>((data[p_index] << 8) | data[p_index + 1]);
    return (sample * p_scale) >> p_shift;
  };
  return { axis(0), axis(2), axis(4) };
}

void run(my_sensor& p_sensor1, my_sensor& p_sensor2);

void application(hardware_i2c& p_hardware_i2c, bit_bang_i2c& p_bit_bang_i2c)
{
  my_sensor sensor1(p_hardware_i2c, 0x68);
  my_sensor sensor2(p_bit_bang_i2c, 0x69);
  run(sensor1, sensor2);
}
