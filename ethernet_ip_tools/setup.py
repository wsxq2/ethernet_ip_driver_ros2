from setuptools import setup

package_name = "ethernet_ip_tools"

setup(
    name=package_name,
    version="0.0.1",
    packages=[package_name],
    data_files=[
        ("share/ament_index/resource_index/packages", ["resource/" + package_name]),
        ("share/" + package_name, ["package.xml"]),
    ],
    install_requires=["setuptools", "PyYAML"],
    maintainer="wsxq2",
    maintainer_email="32768282+wsxq2@users.noreply.github.com",
    description="Offline conversion of CIP EDS files to device YAML.",
    license="MIT",
)
