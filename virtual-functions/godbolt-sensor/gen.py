import re
HEAD='''// Compares two versions of a sensor driver that requires an I2C driver:
//
// 1. with_virtual_functions: the sensor driver accepts every I2C driver
// 2. with_template_class: the sensor driver is a template class, and the type
//    of the I2C driver is its template argument
//
// The code of the sensor driver is the same in both. The functions of the I2C
// drivers are only declared, so the output shows only the sensor driver.

#include <stddef.h>
#include <stdint.h>

struct vector3
{
  int64_t x;
  int64_t y;
  int64_t z;
};

'''
TR='''  %svoid transaction(uint8_t p_address,
   %s                uint8_t const* p_data_out,
   %s                size_t p_out_size,
   %s                uint8_t* p_data_in,
   %s                size_t p_in_size)%s;
'''
def tr(prefix,suffix):
    pad=' '*len(prefix)
    return TR%(prefix,pad,pad,pad,pad,suffix)
def drv(name,base):
    return 'class '+name+(' final : public i2c' if base else '')+'\n{\npublic:\n'+tr('',' override' if base else '')+'};\n\n'
DECL='''class my_sensor
{
public:
  my_sensor(BUS& p_bus, uint8_t p_address);
  void range(uint8_t p_setting);
  vector3 acceleration();
  vector3 angular_velocity();
  int64_t temperature();

private:
  void select_bank(uint8_t p_bank);
  void write(uint8_t p_register, uint8_t p_value);
  void modify(uint8_t p_register, uint8_t p_mask, uint8_t p_value);
  vector3 read_vector(uint8_t p_register, int64_t p_scale, int p_shift);

  BUS* m_bus;
  uint8_t m_address;
  uint8_t m_range = 0;
  bool m_found = false;
};

'''
DEFS='''my_sensor::my_sensor(BUS& p_bus, uint8_t p_address)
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

'''
USE='''void run(%s& p_sensor1, %s& p_sensor2);

void application(hardware_i2c& p_hardware_i2c, bit_bang_i2c& p_bit_bang_i2c)
{
  %s sensor1(p_hardware_i2c, 0x68);
  %s sensor2(p_bit_bang_i2c, 0x69);
  run(sensor1, sensor2);
}
'''
s=HEAD+'namespace with_virtual_functions {\n\nclass i2c\n{\npublic:\n'+tr('virtual ',' = 0')+'};\n\n'
s+=drv('hardware_i2c',1)+drv('bit_bang_i2c',1)+(DECL+DEFS).replace('BUS','i2c')+USE%(('my_sensor',)*4)
s+='\n}  // namespace with_virtual_functions\n\nnamespace with_template_class {\n\n// These I2C drivers have no interface and no virtual functions\n'
s+=drv('hardware_i2c',0)+drv('bit_bang_i2c',0)+'template<class I2c>\n'+DECL.replace('BUS','I2c')
o=[]
for l in DEFS.replace('BUS','I2c').split('\n'):
    if re.match(r'^(\w+ )?my_sensor::',l):
        o.append('template<class I2c>'); l=l.replace('my_sensor::','my_sensor<I2c>::',1)
        if len(l)>80:
            i=l.index('(')+1; l=l.replace(', ',',\n'+' '*i)
    o.append(l)
s+='\n'.join(o)
s+='// Instantiate all functions of the sensor driver, not only the constructors\ntemplate class my_sensor<hardware_i2c>;\ntemplate class my_sensor<bit_bang_i2c>;\n\n'
s+=USE%('my_sensor<hardware_i2c>','my_sensor<bit_bang_i2c>','my_sensor<hardware_i2c>','my_sensor<bit_bang_i2c>')
s+='\n}  // namespace with_template_class\n'
s='\n'.join(l.rstrip() for l in s.split('\n'))
open('sensor.cpp','w').write(s)
print(max(len(l) for l in s.split('\n')))
